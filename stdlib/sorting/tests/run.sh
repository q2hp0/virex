#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/sorting/src stdlib/sorting/tests/test_sorting.vx > "$out"
diff -u stdlib/sorting/tests/expected.txt "$out"
