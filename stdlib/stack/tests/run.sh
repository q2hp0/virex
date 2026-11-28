#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/stack/src stdlib/stack/tests/test_stack.vx > "$out"
diff -u stdlib/stack/tests/expected.txt "$out"
