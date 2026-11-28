# trie module

a pure-virex trie module, organized like every standard library unit:

```text
trie/
  src/trie.vx
  tests/test_trie.vx
  tests/expected.txt
  tests/run.sh
  examples/basic.vx
  docs/api.md
```

run the test from the repository root:

```sh
./build/virex --no-jit -I stdlib/trie/src stdlib/trie/tests/test_trie.vx
```

the ctest entry `virex_stdlib_trie` runs the same script with the built binary
and compares the output byte for byte.
