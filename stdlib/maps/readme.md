# maps module

a pure-virex map module, organized like every standard library unit:

```text
maps/
  src/maps.vx
  tests/test_maps.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/maps/src stdlib/maps/tests/test_maps.vx
```

the ctest entry `virex_stdlib_maps` runs the same script with the built binary
and compares the output byte for byte.
