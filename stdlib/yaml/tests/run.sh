#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/yaml/src stdlib/yaml/tests/test_yaml.vx > "$out"
diff -u stdlib/yaml/tests/expected.txt "$out"
