#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/unionfind/src stdlib/unionfind/tests/test_unionfind.vx > "$out"
diff -u stdlib/unionfind/tests/expected.txt "$out"
