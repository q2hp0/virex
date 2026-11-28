# querystring module

a pure-virex querystring module, organized like every standard library unit:

```text
querystring/
  src/querystring.vx
  tests/test_querystring.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/querystring/src stdlib/querystring/tests/test_querystring.vx
```

the ctest entry `virex_stdlib_querystring` runs the same script with the built binary
and compares the output byte for byte.
