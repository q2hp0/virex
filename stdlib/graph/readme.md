# graph module

a pure-virex adjacency-list graph module, organized like every standard library
unit:

```text
graph/
  src/graph.vx
  tests/test_graph.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/graph/src stdlib/graph/tests/test_graph.vx
```

the ctest entry `virex_stdlib_graph` runs the same script with the built binary
and compares the output byte for byte.
