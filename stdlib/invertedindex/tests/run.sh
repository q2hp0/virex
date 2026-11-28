#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/invertedindex/src stdlib/invertedindex/tests/test_invertedindex.vx > "$out"
diff -u stdlib/invertedindex/tests/expected.txt "$out"
