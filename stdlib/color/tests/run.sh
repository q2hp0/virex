#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/color/src stdlib/color/tests/test_color.vx > "$out"
diff -u stdlib/color/tests/expected.txt "$out"
