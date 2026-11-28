#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/markdown/src stdlib/markdown/tests/test_markdown.vx > "$out"
diff -u stdlib/markdown/tests/expected.txt "$out"
