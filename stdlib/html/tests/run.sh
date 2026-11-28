#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/html/src stdlib/html/tests/test_html.vx > "$out"
diff -u stdlib/html/tests/expected.txt "$out"
