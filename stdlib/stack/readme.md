# stack module

a pure-virex stack module, organized like every standard library unit:

```text
stack/
  src/stack.vx
  tests/test_stack.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/stack/src stdlib/stack/tests/test_stack.vx
```

the ctest entry `virex_stdlib_stack` runs the same script with the built binary
and compares the output byte for byte.
