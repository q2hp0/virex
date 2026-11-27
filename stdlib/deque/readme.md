# deque module

a pure-virex double-ended queue module, organized like every standard library
unit:

```text
deque/
  src/deque.vx
  tests/test_deque.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/deque/src stdlib/deque/tests/test_deque.vx
```

the ctest entry `virex_stdlib_deque` runs the same script with the built binary
and compares the output byte for byte.
