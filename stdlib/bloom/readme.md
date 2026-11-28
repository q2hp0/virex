# bloom module

a pure-virex bloom module, organized like every standard library unit:

```text
bloom/
  src/bloom.vx
  tests/test_bloom.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/bloom/src stdlib/bloom/tests/test_bloom.vx
```

the ctest entry `virex_stdlib_bloom` runs the same script with the built binary
and compares the output byte for byte.
