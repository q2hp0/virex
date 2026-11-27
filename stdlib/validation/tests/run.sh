#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/validation/src stdlib/validation/tests/test_validation.vx > "$out"
diff -u stdlib/validation/tests/expected.txt "$out"
