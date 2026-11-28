# bigint module

a pure-virex bigint module, organized like every standard library unit:

```text
bigint/
  src/bigint.vx
  tests/test_bigint.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/bigint/src stdlib/bigint/tests/test_bigint.vx
```

the ctest entry `virex_stdlib_bigint` runs the same script with the built binary
and compares the output byte for byte.
