#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/bitstream/src stdlib/bitstream/tests/test_bitstream.vx > "$out"
diff -u stdlib/bitstream/tests/expected.txt "$out"
