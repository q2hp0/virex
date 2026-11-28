# bitfield module

a pure-virex bitfield module, organized like every standard library unit:

```text
bitfield/
  src/bitfield.vx
  tests/test_bitfield.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/bitfield/src stdlib/bitfield/tests/test_bitfield.vx
```

the ctest entry `virex_stdlib_bitfield` runs the same script with the built binary
and compares the output byte for byte.
