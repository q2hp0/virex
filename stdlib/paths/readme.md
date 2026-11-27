# paths module

a pure-virex path module, organized like every standard library unit:

```text
paths/
  src/paths.vx
  tests/test_paths.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/paths/src stdlib/paths/tests/test_paths.vx
```

the ctest entry `virex_stdlib_paths` runs the same script with the built binary
and compares the output byte for byte.
