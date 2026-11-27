#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/json/src stdlib/json/tests/test_json.vx > "$out"
diff -u stdlib/json/tests/expected.txt "$out"
