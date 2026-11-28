# canonicaljson module

a pure-virex canonicaljson module, organized like every standard library unit:

```text
canonicaljson/
  src/canonicaljson.vx
  tests/test_canonicaljson.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/canonicaljson/src stdlib/canonicaljson/tests/test_canonicaljson.vx
```

the ctest entry `virex_stdlib_canonicaljson` runs the same script with the built binary
and compares the output byte for byte.
