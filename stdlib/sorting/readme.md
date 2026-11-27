# sorting module

a pure-virex sorting module, organized like every standard library unit:

```text
sorting/
  src/sorting.vx
  tests/test_sorting.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/sorting/src stdlib/sorting/tests/test_sorting.vx
```

the ctest entry `virex_stdlib_sorting` runs the same script with the built binary
and compares the output byte for byte.
