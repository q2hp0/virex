#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/bitfield/src stdlib/bitfield/tests/test_bitfield.vx > "$out"
diff -u stdlib/bitfield/tests/expected.txt "$out"
