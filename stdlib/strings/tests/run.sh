#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/strings/src stdlib/strings/tests/test_strings.vx > "$out"
diff -u stdlib/strings/tests/expected.txt "$out"
