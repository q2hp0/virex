#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/geo/src stdlib/geo/tests/test_geo.vx > "$out"
diff -u stdlib/geo/tests/expected.txt "$out"
