# pagination module

a pure-virex pagination module, organized like every standard library unit:

```text
pagination/
  src/pagination.vx
  tests/test_pagination.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/pagination/src stdlib/pagination/tests/test_pagination.vx
```

the ctest entry `virex_stdlib_pagination` runs the same script with the built binary
and compares the output byte for byte.
