# cache module

a pure-virex lru cache module, organized like every standard library unit:

```text
cache/
  src/cache.vx
  tests/test_cache.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/cache/src stdlib/cache/tests/test_cache.vx
```

the ctest entry `virex_stdlib_cache` runs the same script with the built binary
and compares the output byte for byte.
