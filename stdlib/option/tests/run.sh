#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/option/src stdlib/option/tests/test_option.vx > "$out"
diff -u stdlib/option/tests/expected.txt "$out"
