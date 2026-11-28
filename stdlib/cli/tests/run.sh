#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/cli/src stdlib/cli/tests/test_cli.vx > "$out"
diff -u stdlib/cli/tests/expected.txt "$out"
