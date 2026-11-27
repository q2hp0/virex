#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/deque/src stdlib/deque/tests/test_deque.vx > "$out"
diff -u stdlib/deque/tests/expected.txt "$out"
