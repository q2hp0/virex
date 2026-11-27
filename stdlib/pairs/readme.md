# pairs module

a pure-virex pair module, organized like every standard library unit:

```text
pairs/
  src/pairs.vx
  tests/test_pairs.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/pairs/src stdlib/pairs/tests/test_pairs.vx
```

the ctest entry `virex_stdlib_pairs` runs the same script with the built binary
and compares the output byte for byte.
