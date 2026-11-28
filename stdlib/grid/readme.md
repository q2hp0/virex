# grid module

a pure-virex grid module, organized like every standard library unit:

```text
grid/
  src/grid.vx
  tests/test_grid.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/grid/src stdlib/grid/tests/test_grid.vx
```

the ctest entry `virex_stdlib_grid` runs the same script with the built binary
and compares the output byte for byte.
