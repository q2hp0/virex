# logging module

a pure-virex logging module, organized like every standard library unit:

```text
logging/
  src/logging.vx
  tests/test_logging.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/logging/src stdlib/logging/tests/test_logging.vx
```

the ctest entry `virex_stdlib_logging` runs the same script with the built binary
and compares the output byte for byte.
