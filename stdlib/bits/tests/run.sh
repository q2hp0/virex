#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/bits/src stdlib/bits/tests/test_bits.vx > "$out"
diff -u stdlib/bits/tests/expected.txt "$out"
