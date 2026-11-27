# tree module

a pure-virex binary search tree module, organized like every standard library
unit:

```text
tree/
  src/tree.vx
  tests/test_tree.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/tree/src stdlib/tree/tests/test_tree.vx
```

the ctest entry `virex_stdlib_tree` runs the same script with the built binary
and compares the output byte for byte.
