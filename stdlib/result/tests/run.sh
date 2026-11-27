#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/result/src stdlib/result/tests/test_result.vx > "$out"
diff -u stdlib/result/tests/expected.txt "$out"
