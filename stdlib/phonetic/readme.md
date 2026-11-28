# phonetic module

a pure-virex phonetic module, organized like every standard library unit:

```text
phonetic/
  src/phonetic.vx
  tests/test_phonetic.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/phonetic/src stdlib/phonetic/tests/test_phonetic.vx
```

the ctest entry `virex_stdlib_phonetic` runs the same script with the built binary
and compares the output byte for byte.
