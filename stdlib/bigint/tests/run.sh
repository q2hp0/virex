#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/bigint/src stdlib/bigint/tests/test_bigint.vx > "$out"
diff -u stdlib/bigint/tests/expected.txt "$out"
