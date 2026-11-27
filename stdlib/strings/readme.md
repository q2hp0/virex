# strings module

a small pure-virex string module, organized as a real library unit:

```text
strings/
  src/strings.vx
  tests/test_strings.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/strings/src stdlib/strings/tests/test_strings.vx
```

the ctest entry `virex_stdlib_strings` runs the same script with the built
binary and compares the output byte for byte.
