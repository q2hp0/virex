#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/uuid/src stdlib/uuid/tests/test_uuid.vx > "$out"
diff -u stdlib/uuid/tests/expected.txt "$out"
