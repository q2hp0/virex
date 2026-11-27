#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/encoding/src stdlib/encoding/tests/test_encoding.vx > "$out"
diff -u stdlib/encoding/tests/expected.txt "$out"
