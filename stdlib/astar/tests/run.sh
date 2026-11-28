#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/astar/src stdlib/astar/tests/test_astar.vx > "$out"
diff -u stdlib/astar/tests/expected.txt "$out"
