#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/heap/src stdlib/heap/tests/test_heap.vx > "$out"
diff -u stdlib/heap/tests/expected.txt "$out"
