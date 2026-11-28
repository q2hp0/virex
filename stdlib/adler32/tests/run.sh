#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/adler32/src stdlib/adler32/tests/test_adler32.vx > "$out"
diff -u stdlib/adler32/tests/expected.txt "$out"
