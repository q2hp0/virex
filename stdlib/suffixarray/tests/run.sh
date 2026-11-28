#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/suffixarray/src stdlib/suffixarray/tests/test_suffixarray.vx > "$out"
diff -u stdlib/suffixarray/tests/expected.txt "$out"
