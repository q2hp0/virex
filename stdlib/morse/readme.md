# morse module

a pure-virex morse module, organized like every standard library unit:

```text
morse/
  src/morse.vx
  tests/test_morse.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/morse/src stdlib/morse/tests/test_morse.vx
```

the ctest entry `virex_stdlib_morse` runs the same script with the built binary
and compares the output byte for byte.
