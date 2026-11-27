#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/text/src stdlib/text/tests/test_text.vx > "$out"
diff -u stdlib/text/tests/expected.txt "$out"
