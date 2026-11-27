#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/pairs/src stdlib/pairs/tests/test_pairs.vx > "$out"
diff -u stdlib/pairs/tests/expected.txt "$out"
