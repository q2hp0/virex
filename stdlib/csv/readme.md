# csv module

a pure-virex csv module with a real library tree:

```text
csv/
  src/csv.vx
  tests/test_csv.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/csv/src stdlib/csv/tests/test_csv.vx
```

the ctest entry `virex_stdlib_csv` runs the same script with the built binary
and compares the output byte for byte.
