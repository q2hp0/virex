# polynomial module

a pure-virex polynomial module, organized like every standard library unit:

```text
polynomial/
  src/polynomial.vx
  tests/test_polynomial.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/polynomial/src stdlib/polynomial/tests/test_polynomial.vx
```

the ctest entry `virex_stdlib_polynomial` runs the same script with the built binary
and compares the output byte for byte.
