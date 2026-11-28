# cli module

a pure-virex cli module, organized like every standard library unit:

```text
cli/
  src/cli.vx
  tests/test_cli.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/cli/src stdlib/cli/tests/test_cli.vx
```

the ctest entry `virex_stdlib_cli` runs the same script with the built binary
and compares the output byte for byte.
