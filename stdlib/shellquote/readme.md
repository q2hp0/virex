# shellquote module

a pure-virex shellquote module, organized like every standard library unit:

```text
shellquote/
  src/shellquote.vx
  tests/test_shellquote.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/shellquote/src stdlib/shellquote/tests/test_shellquote.vx
```

the ctest entry `virex_stdlib_shellquote` runs the same script with the built binary
and compares the output byte for byte.
