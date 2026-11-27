#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/cache/src stdlib/cache/tests/test_cache.vx > "$out"
diff -u stdlib/cache/tests/expected.txt "$out"
