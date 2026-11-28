#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/humanize/src stdlib/humanize/tests/test_humanize.vx > "$out"
diff -u stdlib/humanize/tests/expected.txt "$out"
