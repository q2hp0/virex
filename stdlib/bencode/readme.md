# bencode module

a pure-virex bencode module, organized like every standard library unit:

```text
bencode/
  src/bencode.vx
  tests/test_bencode.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/bencode/src stdlib/bencode/tests/test_bencode.vx
```

the ctest entry `virex_stdlib_bencode` runs the same script with the built binary
and compares the output byte for byte.
