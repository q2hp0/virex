#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/lists/src stdlib/lists/tests/test_lists.vx > "$out"
diff -u stdlib/lists/tests/expected.txt "$out"
