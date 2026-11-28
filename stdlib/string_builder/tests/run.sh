#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/string_builder/src stdlib/string_builder/tests/test_string_builder.vx > "$out"
diff -u stdlib/string_builder/tests/expected.txt "$out"
