# priorityqueue module

a pure-virex priorityqueue module, organized like every standard library unit:

```text
priorityqueue/
  src/priorityqueue.vx
  tests/test_priorityqueue.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/priorityqueue/src stdlib/priorityqueue/tests/test_priorityqueue.vx
```

the ctest entry `virex_stdlib_priorityqueue` runs the same script with the built binary
and compares the output byte for byte.
