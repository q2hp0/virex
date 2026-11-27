# result module

a pure-virex result module, organized like every standard library unit:

```text
result/
  src/result.vx
  tests/test_result.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/result/src stdlib/result/tests/test_result.vx
```

the ctest entry `virex_stdlib_result` runs the same script with the built binary
and compares the output byte for byte.
