# ranges module

a pure-virex range module, organized like every standard library unit:

```text
ranges/
  src/ranges.vx
  tests/test_ranges.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/ranges/src stdlib/ranges/tests/test_ranges.vx
```

the ctest entry `virex_stdlib_ranges` runs the same script with the built binary
and compares the output byte for byte.
