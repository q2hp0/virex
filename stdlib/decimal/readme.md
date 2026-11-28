# decimal module

a pure-virex decimal module, organized like every standard library unit:

```text
decimal/
  src/decimal.vx
  tests/test_decimal.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/decimal/src stdlib/decimal/tests/test_decimal.vx
```

the ctest entry `virex_stdlib_decimal` runs the same script with the built binary
and compares the output byte for byte.
