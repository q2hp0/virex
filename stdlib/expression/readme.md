# expression module

a pure-virex expression module, organized like every standard library unit:

```text
expression/
  src/expression.vx
  tests/test_expression.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/expression/src stdlib/expression/tests/test_expression.vx
```

the ctest entry `virex_stdlib_expression` runs the same script with the built binary
and compares the output byte for byte.
