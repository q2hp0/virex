#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/cron/src stdlib/cron/tests/test_cron.vx > "$out"
diff -u stdlib/cron/tests/expected.txt "$out"
