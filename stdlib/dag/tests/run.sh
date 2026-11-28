#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/dag/src stdlib/dag/tests/test_dag.vx > "$out"
diff -u stdlib/dag/tests/expected.txt "$out"
