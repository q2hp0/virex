#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/trie/src stdlib/trie/tests/test_trie.vx > "$out"
diff -u stdlib/trie/tests/expected.txt "$out"
