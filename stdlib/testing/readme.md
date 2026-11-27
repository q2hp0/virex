# testing module

a pure-virex test helper module, organized like every standard library unit:

```text
testing/
  src/testing.vx
  tests/test_testing.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/testing/src stdlib/testing/tests/test_testing.vx
```

the ctest entry `virex_stdlib_testing` runs the same script with the built binary
and compares the output byte for byte.
