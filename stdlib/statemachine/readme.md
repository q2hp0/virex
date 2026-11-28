# statemachine module

a pure-virex statemachine module, organized like every standard library unit:

```text
statemachine/
  src/statemachine.vx
  tests/test_statemachine.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/statemachine/src stdlib/statemachine/tests/test_statemachine.vx
```

the ctest entry `virex_stdlib_statemachine` runs the same script with the built binary
and compares the output byte for byte.
