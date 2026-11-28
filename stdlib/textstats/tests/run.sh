#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/textstats/src stdlib/textstats/tests/test_textstats.vx > "$out"
diff -u stdlib/textstats/tests/expected.txt "$out"
