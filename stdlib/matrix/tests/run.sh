#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/matrix/src stdlib/matrix/tests/test_matrix.vx > "$out"
diff -u stdlib/matrix/tests/expected.txt "$out"
