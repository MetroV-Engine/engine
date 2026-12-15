#!/usr/bin/env bash
# Runs bench_physics_state and keeps its result in the history of the hard
# point: the whole output in results/physics_state/, and one line of numbers
# in results/physics_state.csv (date, commit, label, machine, then the bench's
# own columns). PROGRESS.md reads from them.
#
# Usage, from the repository root:
#   benchmarks/record_physics_state.sh "<what changed>" [all|C1|...|C8]...
#
# Builds the Release benchmark first (cmake-build-bench, see README.md), and
# pins the run to one core when taskset is there: C1 and C2 are timings.

set -euo pipefail

if [[ $# -lt 1 ]]; then
    echo "usage: $0 \"<what changed>\" [all|C1|...|C8]..." >&2
    exit 2
fi
label="$1"
shift

root="$(git rev-parse --show-toplevel)"
build="$root/cmake-build-bench"
results="$root/benchmarks/results"
mkdir -p "$results/physics_state"

if [[ ! -f "$build/build.ninja" && ! -f "$build/Makefile" ]]; then
    cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DENGINE_BUILD_BENCHMARKS=ON \
        -DENGINE_BUILD_TESTS=OFF -DENGINE_BUILD_APP=OFF -DENGINE_BUILD_GUI=OFF
fi
cmake --build "$build" --target bench_physics_state --parallel

commit="$(git -C "$root" rev-parse --short HEAD)"
if ! git -C "$root" diff --quiet HEAD -- src benchmarks/BenchPhysicsState.cpp; then
    commit="$commit-dirty"  # the code measured is not the commit alone
fi
date="$(date +%Y-%m-%dT%H:%M:%S%z)"
machine="$(sed -n 's/^model name[[:space:]]*: //p' /proc/cpuinfo 2>/dev/null | head -n 1)"
machine="${machine:-$(uname -m)}"
slug="$(printf '%s' "$label" | iconv -f utf-8 -t ascii//TRANSLIT 2>/dev/null | tr -cs '[:alnum:]' '-' | sed 's/^-//; s/-$//' | cut -c1-40)"
log="$results/physics_state/$(date +%Y-%m-%d_%H%M%S)_${commit}_${slug}.txt"

runner=()
if command -v taskset > /dev/null; then
    runner=(taskset -c 2)
fi

# The bench exits with 1 while a criterion fails: that is a result, not an error.
"${runner[@]}" "$build/bench_physics_state" "$@" | tee "$log" || true

header="$(sed -n 's/^csv-header: //p' "$log")"
values="$(sed -n 's/^csv-values: //p' "$log")"
if [[ -z "$header" ]]; then
    echo "no csv- lines in the output: nothing recorded" >&2
    exit 1
fi
csv="$results/physics_state.csv"
if [[ ! -f "$csv" ]]; then
    echo "date,commit,label,machine,$header" > "$csv"
elif [[ "$(head -n 1 "$csv")" != "date,commit,label,machine,$header" ]]; then
    # A column was added to the bench: the older rows must get it (empty) first, or the history no longer lines up.
    echo "the bench's columns differ from $csv's header: add the new columns there first, empty in older rows" >&2
    echo "log kept: $log" >&2
    exit 1
fi
quote() { printf '"%s"' "${1//\"/\"\"}"; }
echo "$date,$commit,$(quote "$label"),$(quote "$machine"),$values" >> "$csv"

echo
echo "recorded: $log"
echo "history:  $csv"
