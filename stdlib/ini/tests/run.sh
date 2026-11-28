#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/ini/src stdlib/ini/tests/test_ini.vx > "$out"
diff -u stdlib/ini/tests/expected.txt "$out"
