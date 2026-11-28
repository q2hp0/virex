# ring module

a pure-virex ring module, organized like every standard library unit:

```text
ring/
  src/ring.vx
  tests/test_ring.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/ring/src stdlib/ring/tests/test_ring.vx
```

the ctest entry `virex_stdlib_ring` runs the same script with the built binary
and compares the output byte for byte.
