#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/fuzzy/src stdlib/fuzzy/tests/test_fuzzy.vx > "$out"
diff -u stdlib/fuzzy/tests/expected.txt "$out"
