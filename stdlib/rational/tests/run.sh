#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/rational/src stdlib/rational/tests/test_rational.vx > "$out"
diff -u stdlib/rational/tests/expected.txt "$out"
