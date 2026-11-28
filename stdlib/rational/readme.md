# rational module

a pure-virex rational module, organized like every standard library unit:

```text
rational/
  src/rational.vx
  tests/test_rational.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/rational/src stdlib/rational/tests/test_rational.vx
```

the ctest entry `virex_stdlib_rational` runs the same script with the built binary
and compares the output byte for byte.
