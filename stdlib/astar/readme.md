# astar module

a pure-virex astar module, organized like every standard library unit:

```text
astar/
  src/astar.vx
  tests/test_astar.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/astar/src stdlib/astar/tests/test_astar.vx
```

the ctest entry `virex_stdlib_astar` runs the same script with the built binary
and compares the output byte for byte.
