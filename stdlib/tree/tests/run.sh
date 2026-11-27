#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/tree/src stdlib/tree/tests/test_tree.vx > "$out"
diff -u stdlib/tree/tests/expected.txt "$out"
