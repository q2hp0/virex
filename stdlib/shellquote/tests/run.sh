#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/shellquote/src stdlib/shellquote/tests/test_shellquote.vx > "$out"
diff -u stdlib/shellquote/tests/expected.txt "$out"
