# primes module

a pure-virex primes module, organized like every standard library unit:

```text
primes/
  src/primes.vx
  tests/test_primes.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/primes/src stdlib/primes/tests/test_primes.vx
```

the ctest entry `virex_stdlib_primes` runs the same script with the built binary
and compares the output byte for byte.
