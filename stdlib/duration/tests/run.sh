#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/duration/src stdlib/duration/tests/test_duration.vx > "$out"
diff -u stdlib/duration/tests/expected.txt "$out"
