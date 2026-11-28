#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/expression/src stdlib/expression/tests/test_expression.vx > "$out"
diff -u stdlib/expression/tests/expected.txt "$out"
