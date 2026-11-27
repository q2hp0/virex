# json module

a pure-virex json module, organized like every standard library unit:

```text
json/
  src/json.vx
  tests/test_json.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/json/src stdlib/json/tests/test_json.vx
```

the ctest entry `virex_stdlib_json` runs the same script with the built binary
and compares the output byte for byte.
