# humanize module

a pure-virex humanize module, organized like every standard library unit:

```text
humanize/
  src/humanize.vx
  tests/test_humanize.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/humanize/src stdlib/humanize/tests/test_humanize.vx
```

the ctest entry `virex_stdlib_humanize` runs the same script with the built binary
and compares the output byte for byte.
