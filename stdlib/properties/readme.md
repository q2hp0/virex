# properties module

a pure-virex properties module, organized like every standard library unit:

```text
properties/
  src/properties.vx
  tests/test_properties.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/properties/src stdlib/properties/tests/test_properties.vx
```

the ctest entry `virex_stdlib_properties` runs the same script with the built binary
and compares the output byte for byte.
