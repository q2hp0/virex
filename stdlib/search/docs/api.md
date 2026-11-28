# search

pure-virex searches over sorted lists. import with `--include stdlib/search/src`
and `import "search.vx";`.

every helper works on an already sorted list and returns a list index, never a
copy of the value. comparisons use the language's `<` and `==`, so the list
must hold a single comparable type.

## functions

- `search_lower_bound(xs, key)` returns the first index whose value is not less
  than the key.
- `search_upper_bound(xs, key)` returns the first index whose value is greater
  than the key.
- `search_binary(xs, key)` returns an index for an exact match or `-1`.
- `search_contains(xs, key)` reports whether an exact match exists.
- `search_insert(xs, key)` returns the index where the key belongs.
- `search_nearest(xs, key)` returns the closest value, or `null` for an empty
  list.

## limits

`search_nearest` uses subtraction to compare distances, so it is meant for
numbers. the other helpers work with numbers or strings. callers are
responsible for keeping the input sorted.
