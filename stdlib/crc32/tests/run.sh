#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/crc32/src stdlib/crc32/tests/test_crc32.vx > "$out"
diff -u stdlib/crc32/tests/expected.txt "$out"
