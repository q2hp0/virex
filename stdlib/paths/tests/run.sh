#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/paths/src stdlib/paths/tests/test_paths.vx > "$out"
diff -u stdlib/paths/tests/expected.txt "$out"
