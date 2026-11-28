# string builder module

a pure-virex chunked string builder, organized like every standard library
unit:

```text
string_builder/
  src/string_builder.vx
  tests/test_string_builder.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/string_builder/src stdlib/string_builder/tests/test_string_builder.vx
```

the ctest entry `virex_stdlib_string_builder` runs the same script with the
built binary and compares the output byte for byte.
