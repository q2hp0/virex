# matrix module

a pure-virex dense matrix module, organized like every standard library unit:

```text
matrix/
  src/matrix.vx
  tests/test_matrix.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/matrix/src stdlib/matrix/tests/test_matrix.vx
```

the ctest entry `virex_stdlib_matrix` runs the same script with the built binary
and compares the output byte for byte.
