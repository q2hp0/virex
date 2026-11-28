# segmenttree module

a pure-virex segmenttree module, organized like every standard library unit:

```text
segmenttree/
  src/segmenttree.vx
  tests/test_segmenttree.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/segmenttree/src stdlib/segmenttree/tests/test_segmenttree.vx
```

the ctest entry `virex_stdlib_segmenttree` runs the same script with the built binary
and compares the output byte for byte.
