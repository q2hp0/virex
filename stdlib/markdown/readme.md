# markdown module

a pure-virex markdown module, organized like every standard library unit:

```text
markdown/
  src/markdown.vx
  tests/test_markdown.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/markdown/src stdlib/markdown/tests/test_markdown.vx
```

the ctest entry `virex_stdlib_markdown` runs the same script with the built binary
and compares the output byte for byte.
