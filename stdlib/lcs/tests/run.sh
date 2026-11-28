#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/lcs/src stdlib/lcs/tests/test_lcs.vx > "$out"
diff -u stdlib/lcs/tests/expected.txt "$out"
