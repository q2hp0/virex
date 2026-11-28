# fuzzy module

a pure-virex fuzzy module, organized like every standard library unit:

```text
fuzzy/
  src/fuzzy.vx
  tests/test_fuzzy.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/fuzzy/src stdlib/fuzzy/tests/test_fuzzy.vx
```

the ctest entry `virex_stdlib_fuzzy` runs the same script with the built binary
and compares the output byte for byte.
