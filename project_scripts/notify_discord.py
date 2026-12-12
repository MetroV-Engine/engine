#!/usr/bin/env python3
"""Post the result of a CI workflow run on dev to Discord.

Called by the "notify" job of .github/workflows/build.yml and test-coverage.yml.
Reads its inputs from the environment:
  DISCORD_WEBHOOK_URL  webhook of the Discord channel (repo secret); nothing is sent without it
  RESULT               result of the job being reported (success, failure, cancelled, skipped)
  WORKFLOW             workflow name shown in the message
  GH_TOKEN             token for `gh api`, used to read the logs of the failed jobs
  GITHUB_REPOSITORY, GITHUB_RUN_ID, GITHUB_SHA, GITHUB_SERVER_URL  set by GitHub Actions

It never fails: any problem is printed as a GitHub warning and the script exits 0,
so a Discord outage cannot turn a green CI red.
"""

import json
import os
import re
import subprocess
import sys
import urllib.request
from typing import Callable, Mapping

DISCORD_LIMIT = 2000
MAX_LINE_LENGTH = 300
TRUNCATED_NOTE = "…(truncated, see the run)"
GH_TIMEOUT_SECONDS = 90

_TIMESTAMP = re.compile(r"^\d{4}-\d{2}-\d{2}T[\d:.]+Z ?")
_COLOR = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")
_ERROR = re.compile(r"\b(error|failed)\b|##\[error\]", re.IGNORECASE)
_NOISE = re.compile(r"Process completed with exit code")

Failures = list[tuple[str, list[str]]]


def extract_error_lines(log: str, max_lines: int = 15, fallback_lines: int = 20) -> list[str]:
    """The last error-looking lines of a job log, or its last lines when none look like errors."""
    lines = [_TIMESTAMP.sub("", _COLOR.sub("", line)).rstrip() for line in log.splitlines()]
    lines = [line for line in lines if line.strip() and not _NOISE.search(line)]
    errors = [line for line in lines if _ERROR.search(line)]
    return errors[-max_lines:] if errors else lines[-fallback_lines:]


def _code_block(name: str, lines: list[str]) -> str:
    cleaned = [line.replace("```", "'''")[:MAX_LINE_LENGTH] for line in lines]
    return f"**{name}**\n```\n" + "\n".join(cleaned) + "\n```"


def build_message(workflow: str, result: str, sha: str, run_url: str, failures: Failures) -> str | None:
    """The Discord message for a run, or None when nothing should be sent."""
    where = f"on `dev` (`{sha[:7]}`)"
    footer = f"<{run_url}>"
    if result == "success":
        return f"✅ **{workflow}** passed {where}\n{footer}"
    if result != "failure":
        return None

    parts = [f"❌ **{workflow}** failed {where}"]
    # Room left for the job blocks: the limit minus the header, the footer, the
    # truncation note and the newlines that join the parts.
    budget = DISCORD_LIMIT - len(parts[0]) - len(footer) - len(TRUNCATED_NOTE) - 3
    truncated = False
    for index, (name, lines) in enumerate(failures):
        # Every failed job gets an equal share of what is left, so none is dropped;
        # what a short job leaves unused goes to the next ones.
        share = budget // (len(failures) - index)
        # Keep the last lines of the job (the closest to the failure) that fit its share.
        kept = list(lines)
        block = _code_block(name, kept)
        while kept and len(block) + 1 > share:
            kept.pop(0)
            block = _code_block(name, kept)
        if not kept and lines:
            block = f"**{name}**"[: share - 1]
        truncated = truncated or len(kept) < len(lines)
        parts.append(block)
        budget -= len(block) + 1
    if truncated:
        parts.append(TRUNCATED_NOTE)
    parts.append(footer)
    return "\n".join(parts)


def fetch_failures(repo: str, run_id: str) -> Failures:
    """Name and error lines of each failed job of the run, read with the gh CLI."""
    jobs_json = subprocess.run(
        ["gh", "api", "--paginate", f"repos/{repo}/actions/runs/{run_id}/jobs",
         "--jq", '.jobs[] | select(.conclusion == "failure") | {id, name}'],
        check=True, capture_output=True, text=True, timeout=GH_TIMEOUT_SECONDS,
    ).stdout
    failures: Failures = []
    for line in jobs_json.splitlines():
        job = json.loads(line)
        log = _read_job_log(repo, job["id"])
        lines = extract_error_lines(log) if log is not None else ["(could not read the log)"]
        failures.append((job["name"], lines))
    return failures


def _read_job_log(repo: str, job_id: int) -> str | None:
    # Recent gh refuses to output logs holding color codes without
    # --allow-escape-sequences, and older gh does not know that flag: try both.
    command = ["gh", "api", f"repos/{repo}/actions/jobs/{job_id}/logs"]
    for extra in (["--allow-escape-sequences"], []):
        try:
            logs = subprocess.run(command + extra, capture_output=True, timeout=GH_TIMEOUT_SECONDS)
        except subprocess.TimeoutExpired:
            return None
        if logs.returncode == 0:
            return logs.stdout.decode("utf-8", errors="replace")
    return None


def post_to_discord(webhook_url: str, content: str) -> None:
    payload = {"content": content, "username": "MetroV CI", "allowed_mentions": {"parse": []}}
    request = urllib.request.Request(
        webhook_url,
        data=json.dumps(payload).encode(),
        # Discord rejects urllib's default User-Agent.
        headers={"Content-Type": "application/json", "User-Agent": "MetroV-CI-notifier"},
        method="POST",
    )
    with urllib.request.urlopen(request, timeout=30):
        pass


def _warn(message: str) -> None:
    print(f"::warning::{message}")


def run(
    env: Mapping[str, str],
    fetch: Callable[[str, str], Failures] = fetch_failures,
    post: Callable[[str, str], None] = post_to_discord,
) -> int:
    webhook = env.get("DISCORD_WEBHOOK_URL", "")
    if not webhook:
        _warn("DISCORD_WEBHOOK_URL is not set, no Discord notification sent.")
        return 0

    result = env.get("RESULT", "")
    repo = env.get("GITHUB_REPOSITORY", "")
    run_id = env.get("GITHUB_RUN_ID", "")
    run_url = f"{env.get('GITHUB_SERVER_URL', 'https://github.com')}/{repo}/actions/runs/{run_id}"

    failures: Failures = []
    if result == "failure":
        try:
            failures = fetch(repo, run_id)
        except Exception as error:  # noqa: BLE001 - the message still goes out without the logs
            _warn(f"Could not read the failed jobs: {error}")

    message = build_message(env.get("WORKFLOW", "CI"), result, env.get("GITHUB_SHA", ""), run_url, failures)
    if message is None:
        print(f"Result is '{result}', no Discord notification sent.")
        return 0

    try:
        post(webhook, message)
        print("Discord notification sent.")
    except Exception as error:  # noqa: BLE001 - never fail the CI because of Discord
        _warn(f"Could not post to Discord: {error}")
    return 0


if __name__ == "__main__":
    sys.exit(run(os.environ))
