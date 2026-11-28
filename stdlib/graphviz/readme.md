# graphviz module

a pure-virex graphviz module, organized like every standard library unit:

```text
graphviz/
  src/graphviz.vx
  tests/test_graphviz.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/graphviz/src stdlib/graphviz/tests/test_graphviz.vx
```

the ctest entry `virex_stdlib_graphviz` runs the same script with the built binary
and compares the output byte for byte.
