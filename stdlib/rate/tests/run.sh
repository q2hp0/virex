#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/rate/src stdlib/rate/tests/test_rate.vx > "$out"
diff -u stdlib/rate/tests/expected.txt "$out"
