#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/search/src stdlib/search/tests/test_search.vx > "$out"
diff -u stdlib/search/tests/expected.txt "$out"
