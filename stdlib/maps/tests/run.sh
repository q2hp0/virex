#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/maps/src stdlib/maps/tests/test_maps.vx > "$out"
diff -u stdlib/maps/tests/expected.txt "$out"
