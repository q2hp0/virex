# glob module

a pure-virex glob module with a real library tree:

```text
glob/
  src/glob.vx
  tests/test_glob.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/glob/src stdlib/glob/tests/test_glob.vx
```

the ctest entry `virex_stdlib_glob` runs the same script with the built binary
and compares the output byte for byte.
