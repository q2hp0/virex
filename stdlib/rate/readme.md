# rate module

a pure-virex rate module, organized like every standard library unit:

```text
rate/
  src/rate.vx
  tests/test_rate.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/rate/src stdlib/rate/tests/test_rate.vx
```

the ctest entry `virex_stdlib_rate` runs the same script with the built binary
and compares the output byte for byte.
