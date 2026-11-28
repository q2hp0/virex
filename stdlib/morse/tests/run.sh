#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/morse/src stdlib/morse/tests/test_morse.vx > "$out"
diff -u stdlib/morse/tests/expected.txt "$out"
