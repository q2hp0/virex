# text module

a pure-virex text module, organized like every standard library unit:

```text
text/
  src/text.vx
  tests/test_text.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/text/src stdlib/text/tests/test_text.vx
```

the ctest entry `virex_stdlib_text` runs the same script with the built binary
and compares the output byte for byte.
