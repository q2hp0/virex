#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/polynomial/src stdlib/polynomial/tests/test_polynomial.vx > "$out"
diff -u stdlib/polynomial/tests/expected.txt "$out"
