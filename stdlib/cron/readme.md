# cron module

a pure-virex cron module, organized like every standard library unit:

```text
cron/
  src/cron.vx
  tests/test_cron.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/cron/src stdlib/cron/tests/test_cron.vx
```

the ctest entry `virex_stdlib_cron` runs the same script with the built binary
and compares the output byte for byte.
