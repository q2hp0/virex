#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/bencode/src stdlib/bencode/tests/test_bencode.vx > "$out"
diff -u stdlib/bencode/tests/expected.txt "$out"
