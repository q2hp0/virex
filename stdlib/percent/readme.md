# percent module

a pure-virex percent module, organized like every standard library unit:

```text
percent/
  src/percent.vx
  tests/test_percent.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/percent/src stdlib/percent/tests/test_percent.vx
```

the ctest entry `virex_stdlib_percent` runs the same script with the built binary
and compares the output byte for byte.
