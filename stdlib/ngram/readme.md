# ngram module

a pure-virex ngram module, organized like every standard library unit:

```text
ngram/
  src/ngram.vx
  tests/test_ngram.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/ngram/src stdlib/ngram/tests/test_ngram.vx
```

the ctest entry `virex_stdlib_ngram` runs the same script with the built binary
and compares the output byte for byte.
