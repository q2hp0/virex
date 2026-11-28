#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/template/src stdlib/template/tests/test_template.vx > "$out"
diff -u stdlib/template/tests/expected.txt "$out"
