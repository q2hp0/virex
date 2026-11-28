# jsonpatch module

a pure-virex jsonpatch module, organized like every standard library unit:

```text
jsonpatch/
  src/jsonpatch.vx
  tests/test_jsonpatch.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/jsonpatch/src stdlib/jsonpatch/tests/test_jsonpatch.vx
```

the ctest entry `virex_stdlib_jsonpatch` runs the same script with the built binary
and compares the output byte for byte.
