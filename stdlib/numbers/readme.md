# numbers module

a pure-virex number module, organized like every standard library unit:

```text
numbers/
  src/numbers.vx
  tests/test_numbers.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/numbers/src stdlib/numbers/tests/test_numbers.vx
```

the ctest entry `virex_stdlib_numbers` runs the same script with the built binary
and compares the output byte for byte.
