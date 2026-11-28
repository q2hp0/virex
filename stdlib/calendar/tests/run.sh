#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/calendar/src stdlib/calendar/tests/test_calendar.vx > "$out"
diff -u stdlib/calendar/tests/expected.txt "$out"
