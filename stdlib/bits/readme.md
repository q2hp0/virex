# bits module

a pure-virex bit module, organized like every standard library unit:

```text
bits/
  src/bits.vx
  tests/test_bits.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/bits/src stdlib/bits/tests/test_bits.vx
```

the ctest entry `virex_stdlib_bits` runs the same script with the built binary
and compares the output byte for byte.
