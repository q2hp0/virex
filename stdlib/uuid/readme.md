# uuid module

a pure-virex uuid module with a real library tree:

```text
uuid/
  src/uuid.vx
  tests/test_uuid.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/uuid/src stdlib/uuid/tests/test_uuid.vx
```

the ctest entry `virex_stdlib_uuid` runs the same script with the built binary
and compares the output byte for byte.
