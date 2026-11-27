# interval module

a pure-virex inclusive integer interval module, organized like every standard
library unit:

```text
interval/
  src/interval.vx
  tests/test_interval.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/interval/src stdlib/interval/tests/test_interval.vx
```

the ctest entry `virex_stdlib_interval` runs the same script with the built binary
and compares the output byte for byte.
