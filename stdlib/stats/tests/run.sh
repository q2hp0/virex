#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/stats/src stdlib/stats/tests/test_stats.vx > "$out"
diff -u stdlib/stats/tests/expected.txt "$out"
