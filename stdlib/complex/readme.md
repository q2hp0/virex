# complex module

a pure-virex complex module, organized like every standard library unit:

```text
complex/
  src/complex.vx
  tests/test_complex.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/complex/src stdlib/complex/tests/test_complex.vx
```

the ctest entry `virex_stdlib_complex` runs the same script with the built binary
and compares the output byte for byte.
