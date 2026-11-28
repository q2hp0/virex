# yaml module

a pure-virex yaml module, organized like every standard library unit:

```text
yaml/
  src/yaml.vx
  tests/test_yaml.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/yaml/src stdlib/yaml/tests/test_yaml.vx
```

the ctest entry `virex_stdlib_yaml` runs the same script with the built binary
and compares the output byte for byte.
