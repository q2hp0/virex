# url module

a pure-virex url value module, organized like every standard library unit:

```text
url/
  src/url.vx
  tests/test_url.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/url/src stdlib/url/tests/test_url.vx
```

the ctest entry `virex_stdlib_url` runs the same script with the built binary
and compares the output byte for byte.
