#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/jsonpointer/src stdlib/jsonpointer/tests/test_jsonpointer.vx > "$out"
diff -u stdlib/jsonpointer/tests/expected.txt "$out"
