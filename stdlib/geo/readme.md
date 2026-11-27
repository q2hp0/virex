# geo module

a pure-virex geo module, organized like every standard library unit:

```text
geo/
  src/geo.vx
  tests/test_geo.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/geo/src stdlib/geo/tests/test_geo.vx
```

the ctest entry `virex_stdlib_geo` runs the same script with the built binary
and compares the output byte for byte.
