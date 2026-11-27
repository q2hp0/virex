# regex module

a pure-virex regex module with a real library tree:

```text
regex/
  src/regex.vx
  tests/test_regex.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/regex/src stdlib/regex/tests/test_regex.vx
```

the ctest entry `virex_stdlib_regex` runs the same script with the built binary
and compares the output byte for byte.
