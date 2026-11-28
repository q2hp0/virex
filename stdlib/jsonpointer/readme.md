# jsonpointer module

a pure-virex jsonpointer module, organized like every standard library unit:

```text
jsonpointer/
  src/jsonpointer.vx
  tests/test_jsonpointer.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/jsonpointer/src stdlib/jsonpointer/tests/test_jsonpointer.vx
```

the ctest entry `virex_stdlib_jsonpointer` runs the same script with the built binary
and compares the output byte for byte.
