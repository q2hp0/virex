#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/properties/src stdlib/properties/tests/test_properties.vx > "$out"
diff -u stdlib/properties/tests/expected.txt "$out"
