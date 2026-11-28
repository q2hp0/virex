# html module

a pure-virex html module, organized like every standard library unit:

```text
html/
  src/html.vx
  tests/test_html.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/html/src stdlib/html/tests/test_html.vx
```

the ctest entry `virex_stdlib_html` runs the same script with the built binary
and compares the output byte for byte.
