# roman module

a pure-virex roman module, organized like every standard library unit:

```text
roman/
  src/roman.vx
  tests/test_roman.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/roman/src stdlib/roman/tests/test_roman.vx
```

the ctest entry `virex_stdlib_roman` runs the same script with the built binary
and compares the output byte for byte.
