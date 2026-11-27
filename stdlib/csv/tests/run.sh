#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/csv/src stdlib/csv/tests/test_csv.vx > "$out"
diff -u stdlib/csv/tests/expected.txt "$out"
