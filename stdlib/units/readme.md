# units module

a pure-virex units module, organized like every standard library unit:

```text
units/
  src/units.vx
  tests/test_units.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/units/src stdlib/units/tests/test_units.vx
```

the ctest entry `virex_stdlib_units` runs the same script with the built binary
and compares the output byte for byte.
