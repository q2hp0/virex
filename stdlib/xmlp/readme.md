# xmlp module

a pure-virex xmlp module, organized like every standard library unit:

```text
xmlp/
  src/xmlp.vx
  tests/test_xmlp.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/xmlp/src stdlib/xmlp/tests/test_xmlp.vx
```

the ctest entry `virex_stdlib_xmlp` runs the same script with the built binary
and compares the output byte for byte.
