# duration module

a pure-virex duration module with a real library tree:

```text
duration/
  src/duration.vx
  tests/test_duration.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/duration/src stdlib/duration/tests/test_duration.vx
```

the ctest entry `virex_stdlib_duration` runs the same script with the built
binary and compares the output byte for byte.
