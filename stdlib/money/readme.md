# money module

a pure-virex money module, organized like every standard library unit:

```text
money/
  src/money.vx
  tests/test_money.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/money/src stdlib/money/tests/test_money.vx
```

the ctest entry `virex_stdlib_money` runs the same script with the built binary
and compares the output byte for byte.
