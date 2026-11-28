#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/querystring/src stdlib/querystring/tests/test_querystring.vx > "$out"
diff -u stdlib/querystring/tests/expected.txt "$out"
