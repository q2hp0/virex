# lists module

a pure-virex list module, organized like every standard library unit:

```text
lists/
  src/lists.vx
  tests/test_lists.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/lists/src stdlib/lists/tests/test_lists.vx
```

the ctest entry `virex_stdlib_lists` runs the same script with the built binary
and compares the output byte for byte.
