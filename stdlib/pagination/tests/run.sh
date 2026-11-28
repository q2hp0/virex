#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/pagination/src stdlib/pagination/tests/test_pagination.vx > "$out"
diff -u stdlib/pagination/tests/expected.txt "$out"
