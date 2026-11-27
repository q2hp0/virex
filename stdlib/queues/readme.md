# queues module

a pure-virex queue and stack module, organized like every standard library unit:

```text
queues/
  src/queues.vx
  tests/test_queues.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/queues/src stdlib/queues/tests/test_queues.vx
```

the ctest entry `virex_stdlib_queues` runs the same script with the built binary
and compares the output byte for byte.
