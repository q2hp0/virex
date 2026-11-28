# textstats module

a pure-virex textstats module, organized like every standard library unit:

```text
textstats/
  src/textstats.vx
  tests/test_textstats.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/textstats/src stdlib/textstats/tests/test_textstats.vx
```

the ctest entry `virex_stdlib_textstats` runs the same script with the built binary
and compares the output byte for byte.
