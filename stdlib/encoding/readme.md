# encoding module

a pure-virex encoding module, organized like every standard library unit:

```text
encoding/
  src/encoding.vx
  tests/test_encoding.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/encoding/src stdlib/encoding/tests/test_encoding.vx
```

the ctest entry `virex_stdlib_encoding` runs the same script with the built
binary and compares the output byte for byte.
