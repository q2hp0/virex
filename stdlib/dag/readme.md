# dag module

a pure-virex dag module, organized like every standard library unit:

```text
dag/
  src/dag.vx
  tests/test_dag.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/dag/src stdlib/dag/tests/test_dag.vx
```

the ctest entry `virex_stdlib_dag` runs the same script with the built binary
and compares the output byte for byte.
