# orderedmap module

a pure-virex orderedmap module, organized like every standard library unit:

```text
orderedmap/
  src/orderedmap.vx
  tests/test_orderedmap.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/orderedmap/src stdlib/orderedmap/tests/test_orderedmap.vx
```

the ctest entry `virex_stdlib_orderedmap` runs the same script with the built binary
and compares the output byte for byte.
