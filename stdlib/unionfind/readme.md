# unionfind module

a pure-virex unionfind module, organized like every standard library unit:

```text
unionfind/
  src/unionfind.vx
  tests/test_unionfind.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/unionfind/src stdlib/unionfind/tests/test_unionfind.vx
```

the ctest entry `virex_stdlib_unionfind` runs the same script with the built binary
and compares the output byte for byte.
