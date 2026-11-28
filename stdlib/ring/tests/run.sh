#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/ring/src stdlib/ring/tests/test_ring.vx > "$out"
diff -u stdlib/ring/tests/expected.txt "$out"
