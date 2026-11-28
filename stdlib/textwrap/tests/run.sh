#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/textwrap/src stdlib/textwrap/tests/test_textwrap.vx > "$out"
diff -u stdlib/textwrap/tests/expected.txt "$out"
