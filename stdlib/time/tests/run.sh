#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/time/src stdlib/time/tests/test_time.vx > "$out"
diff -u stdlib/time/tests/expected.txt "$out"
