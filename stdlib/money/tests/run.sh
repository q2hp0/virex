#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/money/src stdlib/money/tests/test_money.vx > "$out"
diff -u stdlib/money/tests/expected.txt "$out"
