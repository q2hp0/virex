# time module

a pure-virex time module, organized like every standard library unit:

```text
time/
  src/time.vx
  tests/test_time.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/time/src stdlib/time/tests/test_time.vx
```

the ctest entry `virex_stdlib_time` runs the same script with the built binary
and compares the output byte for byte.
