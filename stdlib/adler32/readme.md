# adler32 module

a pure-virex adler32 module, organized like every standard library unit:

```text
adler32/
  src/adler32.vx
  tests/test_adler32.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/adler32/src stdlib/adler32/tests/test_adler32.vx
```

the ctest entry `virex_stdlib_adler32` runs the same script with the built binary
and compares the output byte for byte.
