# ini module

a pure-virex ini module, organized like every standard library unit:

```text
ini/
  src/ini.vx
  tests/test_ini.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/ini/src stdlib/ini/tests/test_ini.vx
```

the ctest entry `virex_stdlib_ini` runs the same script with the built binary
and compares the output byte for byte.
