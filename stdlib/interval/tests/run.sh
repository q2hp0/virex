#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/interval/src stdlib/interval/tests/test_interval.vx > "$out"
diff -u stdlib/interval/tests/expected.txt "$out"
