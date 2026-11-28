# trie

pure-virex prefix trie over strings. import with `--include stdlib/trie/src`
and `import "trie.vx";`.

each node is a map from one character to the next node, and the special key
`#` marks a completed word. words are sorted before being returned so tests
and output stay stable.

## functions

- `trie_new()` builds an empty trie.
- `trie_insert(trie, word)` adds one word and returns the trie.
- `trie_has(trie, word)` checks an exact word.
- `trie_has_prefix(trie, prefix)` checks whether a path exists.
- `trie_words(trie)` lists every stored word in sorted order.
- `trie_count(trie)` counts stored words.

## limits

characters are read one byte at a time, which is exact for ascii text. the
trie stores no counts, so inserting the same word twice does not change the
result.
