# template module

a pure-virex template module, organized like every standard library unit:

```text
template/
  src/template.vx
  tests/test_template.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/template/src stdlib/template/tests/test_template.vx
```

the ctest entry `virex_stdlib_template` runs the same script with the built binary
and compares the output byte for byte.
