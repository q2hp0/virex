# texttable module

a pure-virex texttable module, organized like every standard library unit:

```text
texttable/
  src/texttable.vx
  tests/test_texttable.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/texttable/src stdlib/texttable/tests/test_texttable.vx
```

the ctest entry `virex_stdlib_texttable` runs the same script with the built binary
and compares the output byte for byte.
