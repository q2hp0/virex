#!/usr/bin/env bash
set -euo pipefail

virex="$1"
root="$2"
out="$(mktemp)"
trap 'rm -f "$out"' EXIT

cd "$root"
"$virex" --no-jit -I stdlib/primes/src stdlib/primes/tests/test_primes.vx > "$out"
diff -u stdlib/primes/tests/expected.txt "$out"
