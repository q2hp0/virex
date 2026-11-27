#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/sets/src stdlib/sets/tests/test_sets.vx > "$out"
diff -u stdlib/sets/tests/expected.txt "$out"
