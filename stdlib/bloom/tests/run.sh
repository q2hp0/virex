#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/bloom/src stdlib/bloom/tests/test_bloom.vx > "$out"
diff -u stdlib/bloom/tests/expected.txt "$out"
