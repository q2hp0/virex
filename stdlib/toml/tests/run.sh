#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/toml/src stdlib/toml/tests/test_toml.vx > "$out"
diff -u stdlib/toml/tests/expected.txt "$out"
