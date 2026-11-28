#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/complex/src stdlib/complex/tests/test_complex.vx > "$out"
diff -u stdlib/complex/tests/expected.txt "$out"
