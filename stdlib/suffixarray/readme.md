# suffixarray module

a pure-virex suffixarray module, organized like every standard library unit:

```text
suffixarray/
  src/suffixarray.vx
  tests/test_suffixarray.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/suffixarray/src stdlib/suffixarray/tests/test_suffixarray.vx
```

the ctest entry `virex_stdlib_suffixarray` runs the same script with the built binary
and compares the output byte for byte.
