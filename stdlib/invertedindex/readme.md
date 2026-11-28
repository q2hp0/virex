# invertedindex module

a pure-virex invertedindex module, organized like every standard library unit:

```text
invertedindex/
  src/invertedindex.vx
  tests/test_invertedindex.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/invertedindex/src stdlib/invertedindex/tests/test_invertedindex.vx
```

the ctest entry `virex_stdlib_invertedindex` runs the same script with the built binary
and compares the output byte for byte.
