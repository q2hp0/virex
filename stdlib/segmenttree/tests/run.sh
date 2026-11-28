#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/segmenttree/src stdlib/segmenttree/tests/test_segmenttree.vx > "$out"
diff -u stdlib/segmenttree/tests/expected.txt "$out"
