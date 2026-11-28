# ipaddr module

a pure-virex ipaddr module, organized like every standard library unit:

```text
ipaddr/
  src/ipaddr.vx
  tests/test_ipaddr.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/ipaddr/src stdlib/ipaddr/tests/test_ipaddr.vx
```

the ctest entry `virex_stdlib_ipaddr` runs the same script with the built binary
and compares the output byte for byte.
