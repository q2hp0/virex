#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/texttable/src stdlib/texttable/tests/test_texttable.vx > "$out"
diff -u stdlib/texttable/tests/expected.txt "$out"
