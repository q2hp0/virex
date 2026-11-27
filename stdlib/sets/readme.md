# sets module

a pure-virex set module, organized like every standard library unit:

```text
sets/
  src/sets.vx
  tests/test_sets.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/sets/src stdlib/sets/tests/test_sets.vx
```

the ctest entry `virex_stdlib_sets` runs the same script with the built binary
and compares the output byte for byte.
