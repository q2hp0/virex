# textwrap module

a pure-virex textwrap module, organized like every standard library unit:

```text
textwrap/
  src/textwrap.vx
  tests/test_textwrap.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/textwrap/src stdlib/textwrap/tests/test_textwrap.vx
```

the ctest entry `virex_stdlib_textwrap` runs the same script with the built binary
and compares the output byte for byte.
