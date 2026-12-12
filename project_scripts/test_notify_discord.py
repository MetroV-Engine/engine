"""Tests for notify_discord.py. Run: cd project_scripts && python3 -m unittest test_notify_discord -v"""

import unittest

from notify_discord import DISCORD_LIMIT, build_message, extract_error_lines, run

RUN_URL = "https://x/run/1"
SHA = "abcdef1234"


class ExtractErrorLinesTest(unittest.TestCase):
    def test_strips_timestamps(self):
        log = "2026-12-12T10:00:00.1234567Z foo.cpp:3: error: boom"
        self.assertEqual(extract_error_lines(log), ["foo.cpp:3: error: boom"])

    def test_strips_color_codes(self):
        log = "2026-12-12T10:00:00.1234567Z \x1b[31;1mfoo.cpp:3: error: boom\x1b[0m"
        self.assertEqual(extract_error_lines(log), ["foo.cpp:3: error: boom"])

    def test_ignores_werror_flags(self):
        log = "c++ -Werror -o x.o\nfoo.cpp:3: error: boom"
        self.assertEqual(extract_error_lines(log), ["foo.cpp:3: error: boom"])

    def test_keeps_failed_and_gh_error_lines(self):
        log = "\n".join([
            "-- Configuring done",
            "  3/10 Test #3: physics ....***Failed",
            "FAILED: src/x.o",
            "##[error]Missing file",
        ])
        self.assertEqual(
            extract_error_lines(log),
            ["  3/10 Test #3: physics ....***Failed", "FAILED: src/x.o", "##[error]Missing file"],
        )

    def test_drops_exit_code_line(self):
        log = "step one\nstep two\n##[error]Process completed with exit code 1."
        self.assertEqual(extract_error_lines(log), ["step one", "step two"])

    def test_fallback_last_lines(self):
        log = "\n".join(f"line {i}" for i in range(30))
        self.assertEqual(extract_error_lines(log), [f"line {i}" for i in range(10, 30)])

    def test_keeps_last_matches(self):
        log = "\n".join(f"error {i}" for i in range(40))
        self.assertEqual(extract_error_lines(log), [f"error {i}" for i in range(25, 40)])


class BuildMessageTest(unittest.TestCase):
    def test_success_message(self):
        self.assertEqual(
            build_message("Build", "success", SHA, RUN_URL, []),
            "✅ **Build** passed on `dev` (`abcdef1`)\n<https://x/run/1>",
        )

    def test_failure_message(self):
        msg = build_message(
            "Build", "failure", SHA, RUN_URL, [("Compile on ubuntu-latest", ["foo.cpp:3: error: boom"])]
        )
        self.assertTrue(msg.startswith("❌ **Build** failed on `dev` (`abcdef1`)"))
        self.assertIn("**Compile on ubuntu-latest**\n```\nfoo.cpp:3: error: boom\n```", msg)
        self.assertTrue(msg.endswith("<https://x/run/1>"))

    def test_cancelled_and_skipped_send_nothing(self):
        self.assertIsNone(build_message("Build", "cancelled", SHA, RUN_URL, []))
        self.assertIsNone(build_message("Build", "skipped", SHA, RUN_URL, []))

    def test_long_failure_fits(self):
        failures = [(f"Compile on os{j}", ["e" * 200] * 15) for j in range(3)]
        msg = build_message("Build", "failure", SHA, RUN_URL, failures)
        self.assertLessEqual(len(msg), DISCORD_LIMIT)
        self.assertEqual(msg.count("```") % 2, 0)
        self.assertTrue(msg.endswith("<https://x/run/1>"))
        self.assertIn("Compile on os0", msg)

    def test_long_failure_names_every_job(self):
        failures = [(f"Compile on os{j}", [f"os{j} error {i} " + "e" * 500 for i in range(15)]) for j in range(3)]
        msg = build_message("Build", "failure", SHA, RUN_URL, failures)
        self.assertLessEqual(len(msg), DISCORD_LIMIT)
        self.assertEqual(msg.count("```") % 2, 0)
        for j in range(3):
            self.assertIn(f"**Compile on os{j}**", msg)
            self.assertIn(f"os{j} error 14 ", msg)  # each job keeps its last line
        self.assertTrue(msg.endswith("<https://x/run/1>"))

    def test_backticks_in_log_are_neutralised(self):
        msg = build_message("Build", "failure", SHA, RUN_URL, [("job", ["x ``` y"])])
        self.assertIn("x ''' y", msg)


ENV = {
    "DISCORD_WEBHOOK_URL": "https://discord.test/hook",
    "WORKFLOW": "Build",
    "GITHUB_REPOSITORY": "o/r",
    "GITHUB_RUN_ID": "1",
    "GITHUB_SHA": SHA,
    "GITHUB_SERVER_URL": "https://github.com",
}


class RunTest(unittest.TestCase):
    def setUp(self):
        self.posted = []
        self.fetched = []

    def post(self, url, content):
        self.posted.append((url, content))

    def fetch(self, repo, run_id):
        self.fetched.append((repo, run_id))
        return [("Compile on macos-latest", ["boom error here"])]

    def test_run_without_webhook_posts_nothing(self):
        env = {k: v for k, v in ENV.items() if k != "DISCORD_WEBHOOK_URL"} | {"RESULT": "failure"}
        self.assertEqual(run(env, fetch=self.fetch, post=self.post), 0)
        self.assertEqual(self.posted, [])
        self.assertEqual(self.fetched, [])

    def test_run_success_posts_once(self):
        self.assertEqual(run(ENV | {"RESULT": "success"}, fetch=self.fetch, post=self.post), 0)
        self.assertEqual(len(self.posted), 1)
        url, content = self.posted[0]
        self.assertEqual(url, "https://discord.test/hook")
        self.assertTrue(content.startswith("✅ **Build**"))
        self.assertIn("<https://github.com/o/r/actions/runs/1>", content)
        self.assertEqual(self.fetched, [])

    def test_run_failure_uses_fetched_errors(self):
        run(ENV | {"RESULT": "failure"}, fetch=self.fetch, post=self.post)
        self.assertEqual(self.fetched, [("o/r", "1")])
        content = self.posted[0][1]
        self.assertIn("Compile on macos-latest", content)
        self.assertIn("boom error here", content)

    def test_run_cancelled_posts_nothing(self):
        self.assertEqual(run(ENV | {"RESULT": "cancelled"}, fetch=self.fetch, post=self.post), 0)
        self.assertEqual(self.posted, [])

    def test_run_swallows_post_errors(self):
        def failing_post(url, content):
            raise OSError("discord down")

        self.assertEqual(run(ENV | {"RESULT": "success"}, fetch=self.fetch, post=failing_post), 0)

    def test_run_swallows_fetch_errors(self):
        def failing_fetch(repo, run_id):
            raise RuntimeError("gh broke")

        self.assertEqual(run(ENV | {"RESULT": "failure"}, fetch=failing_fetch, post=self.post), 0)
        self.assertEqual(len(self.posted), 1)
        self.assertTrue(self.posted[0][1].startswith("❌ **Build** failed"))


if __name__ == "__main__":
    unittest.main()
