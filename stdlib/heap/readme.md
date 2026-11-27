# heap module

a pure-virex min-heap module, organized like every standard library unit:

```text
heap/
  src/heap.vx
  tests/test_heap.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/heap/src stdlib/heap/tests/test_heap.vx
```

the ctest entry `virex_stdlib_heap` runs the same script with the built binary
and compares the output byte for byte.
