# search module

a pure-virex search module, organized like every standard library unit:

```text
search/
  src/search.vx
  tests/test_search.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/search/src stdlib/search/tests/test_search.vx
```

the ctest entry `virex_stdlib_search` runs the same script with the built binary
and compares the output byte for byte.
