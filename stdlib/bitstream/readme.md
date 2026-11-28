# bitstream module

a pure-virex bitstream module, organized like every standard library unit:

```text
bitstream/
  src/bitstream.vx
  tests/test_bitstream.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/bitstream/src stdlib/bitstream/tests/test_bitstream.vx
```

the ctest entry `virex_stdlib_bitstream` runs the same script with the built binary
and compares the output byte for byte.
