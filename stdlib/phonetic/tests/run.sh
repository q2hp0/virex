#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/phonetic/src stdlib/phonetic/tests/test_phonetic.vx > "$out"
diff -u stdlib/phonetic/tests/expected.txt "$out"
