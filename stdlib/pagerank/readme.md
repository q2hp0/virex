# pagerank module

a pure-virex pagerank module, organized like every standard library unit:

```text
pagerank/
  src/pagerank.vx
  tests/test_pagerank.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/pagerank/src stdlib/pagerank/tests/test_pagerank.vx
```

the ctest entry `virex_stdlib_pagerank` runs the same script with the built binary
and compares the output byte for byte.
