#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/pagerank/src stdlib/pagerank/tests/test_pagerank.vx > "$out"
diff -u stdlib/pagerank/tests/expected.txt "$out"
