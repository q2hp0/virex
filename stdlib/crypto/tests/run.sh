#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/crypto/src stdlib/crypto/tests/test_crypto.vx > "$out"
diff -u stdlib/crypto/tests/expected.txt "$out"
