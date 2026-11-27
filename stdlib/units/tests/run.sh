#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/units/src stdlib/units/tests/test_units.vx > "$out"
diff -u stdlib/units/tests/expected.txt "$out"
