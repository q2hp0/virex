#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/orderedmap/src stdlib/orderedmap/tests/test_orderedmap.vx > "$out"
diff -u stdlib/orderedmap/tests/expected.txt "$out"
