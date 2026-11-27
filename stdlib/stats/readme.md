# stats module

a pure-virex stats module, organized like every standard library unit:

```text
stats/
  src/stats.vx
  tests/test_stats.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/stats/src stdlib/stats/tests/test_stats.vx
```

the ctest entry `virex_stdlib_stats` runs the same script with the built binary
and compares the output byte for byte.
