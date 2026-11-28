# lcs module

a pure-virex lcs module, organized like every standard library unit:

```text
lcs/
  src/lcs.vx
  tests/test_lcs.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/lcs/src stdlib/lcs/tests/test_lcs.vx
```

the ctest entry `virex_stdlib_lcs` runs the same script with the built binary
and compares the output byte for byte.
