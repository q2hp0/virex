#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/testing/src stdlib/testing/tests/test_testing.vx > "$out"
diff -u stdlib/testing/tests/expected.txt "$out"
