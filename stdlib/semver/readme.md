# semver module

a pure-virex semver module, organized like every standard library unit:

```text
semver/
  src/semver.vx
  tests/test_semver.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/semver/src stdlib/semver/tests/test_semver.vx
```

the ctest entry `virex_stdlib_semver` runs the same script with the built binary
and compares the output byte for byte.
