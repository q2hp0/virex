#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/semver/src stdlib/semver/tests/test_semver.vx > "$out"
diff -u stdlib/semver/tests/expected.txt "$out"
