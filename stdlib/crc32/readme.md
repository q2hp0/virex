# crc32 module

a pure-virex crc32 module, organized like every standard library unit:

```text
crc32/
  src/crc32.vx
  tests/test_crc32.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/crc32/src stdlib/crc32/tests/test_crc32.vx
```

the ctest entry `virex_stdlib_crc32` runs the same script with the built binary
and compares the output byte for byte.
