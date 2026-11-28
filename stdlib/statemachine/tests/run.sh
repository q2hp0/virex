#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/statemachine/src stdlib/statemachine/tests/test_statemachine.vx > "$out"
diff -u stdlib/statemachine/tests/expected.txt "$out"
