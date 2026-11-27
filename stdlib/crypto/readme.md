# crypto module

a pure-virex crypto module, organized like every standard library unit:

```text
crypto/
  src/crypto.vx
  tests/test_crypto.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/crypto/src stdlib/crypto/tests/test_crypto.vx
```

the ctest entry `virex_stdlib_crypto` runs the same script with the built binary
and compares the output byte for byte.
