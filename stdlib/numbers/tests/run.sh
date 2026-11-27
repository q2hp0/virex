#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/numbers/src stdlib/numbers/tests/test_numbers.vx > "$out"
diff -u stdlib/numbers/tests/expected.txt "$out"
