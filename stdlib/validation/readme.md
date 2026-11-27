# validation module

a pure-virex validation module, organized like every standard library unit:

```text
validation/
  src/validation.vx
  tests/test_validation.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/validation/src stdlib/validation/tests/test_validation.vx
```

the ctest entry `virex_stdlib_validation` runs the same script with the built
binary and compares the output byte for byte.
