#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/percent/src stdlib/percent/tests/test_percent.vx > "$out"
diff -u stdlib/percent/tests/expected.txt "$out"
