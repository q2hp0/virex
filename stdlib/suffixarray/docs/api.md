# suffixarray

pure-virex suffix arrays for strings. import with
`--include stdlib/suffixarray/src` and `import "suffixarray.vx";`.

the array is built by sorting suffix strings with insertion sort, then reusing
it for searches and repeat detection.

## functions

- `suf_indexes(text)` lists start offsets in suffix order.
- `suf_suffixes(text)` returns the sorted suffix strings.
- `suf_search(text, pattern)` lists every start where a suffix begins with a
  pattern.
- `suf_lcp(left, right)` counts the shared prefix length of two strings.
- `suf_longest_repeat(text)` returns the longest shared prefix of adjacent
  suffixes.

## limits

insertion sort is simple rather than fast, so long strings are not a good fit.
an empty pattern returns no matches instead of every position.
