#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/url/src stdlib/url/tests/test_url.vx > "$out"
diff -u stdlib/url/tests/expected.txt "$out"
