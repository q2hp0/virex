#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/jsonpatch/src stdlib/jsonpatch/tests/test_jsonpatch.vx > "$out"
diff -u stdlib/jsonpatch/tests/expected.txt "$out"
