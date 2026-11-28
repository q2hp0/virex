#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/grid/src stdlib/grid/tests/test_grid.vx > "$out"
diff -u stdlib/grid/tests/expected.txt "$out"
