#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/graph/src stdlib/graph/tests/test_graph.vx > "$out"
diff -u stdlib/graph/tests/expected.txt "$out"
