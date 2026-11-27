#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/queues/src stdlib/queues/tests/test_queues.vx > "$out"
diff -u stdlib/queues/tests/expected.txt "$out"
