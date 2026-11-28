#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/graphviz/src stdlib/graphviz/tests/test_graphviz.vx > "$out"
diff -u stdlib/graphviz/tests/expected.txt "$out"
