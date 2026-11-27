# option module

a pure-virex optional value module, organized like every standard library unit:

```text
option/
  src/option.vx
  tests/test_option.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/option/src stdlib/option/tests/test_option.vx
```

the ctest entry `virex_stdlib_option` runs the same script with the built binary
and compares the output byte for byte.
