# combinatorics module

a pure-virex combinatorics module, organized like every standard library unit:

```text
combinatorics/
  src/combinatorics.vx
  tests/test_combinatorics.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/combinatorics/src stdlib/combinatorics/tests/test_combinatorics.vx
```

the ctest entry `virex_stdlib_combinatorics` runs the same script with the built binary
and compares the output byte for byte.
