# diff module

a pure-virex diff module, organized like every standard library unit:

```text
diff/
  src/diff.vx
  tests/test_diff.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/diff/src stdlib/diff/tests/test_diff.vx
```

the ctest entry `virex_stdlib_diff` runs the same script with the built binary
and compares the output byte for byte.
