#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/sequence/src stdlib/sequence/tests/test_sequence.vx > "$out"
diff -u stdlib/sequence/tests/expected.txt "$out"
