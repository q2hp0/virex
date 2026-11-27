# color module

a pure-virex color module, organized like every standard library unit:

```text
color/
  src/color.vx
  tests/test_color.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/color/src stdlib/color/tests/test_color.vx
```

the ctest entry `virex_stdlib_color` runs the same script with the built binary
and compares the output byte for byte.
