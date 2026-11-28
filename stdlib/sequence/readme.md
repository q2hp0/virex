# sequence module

a pure-virex sequence module, organized like every standard library unit:

```text
sequence/
  src/sequence.vx
  tests/test_sequence.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/sequence/src stdlib/sequence/tests/test_sequence.vx
```

the ctest entry `virex_stdlib_sequence` runs the same script with the built binary
and compares the output byte for byte.
