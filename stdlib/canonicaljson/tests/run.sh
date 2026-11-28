#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/canonicaljson/src stdlib/canonicaljson/tests/test_canonicaljson.vx > "$out"
diff -u stdlib/canonicaljson/tests/expected.txt "$out"
