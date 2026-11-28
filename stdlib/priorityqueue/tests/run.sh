#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/priorityqueue/src stdlib/priorityqueue/tests/test_priorityqueue.vx > "$out"
diff -u stdlib/priorityqueue/tests/expected.txt "$out"
