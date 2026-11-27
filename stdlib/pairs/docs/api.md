# pairs

pure-virex pair helpers built on a two field record. import with
`--include stdlib/pairs/src` and `import "pairs.vx";`.

a `Pair` prints as `Pair{first: ..., second: ...}` and supports normal field
access, so it can be used wherever a small labelled tuple is useful.

## functions

- `pair(a, b)` builds a pair.
- `pair_first(p)` and `pair_second(p)` read fields.
- `pair_swap(p)` exchanges them.
- `pair_map_first(p, f)` and `pair_map_second(p, f)` apply a callback.
- `pair_to_list(p)` and `pair_from_list(xs)` convert to and from a two item
  list; `pair_from_list` throws on any other length.
- `pairs_from_map(m)` returns key/value pairs with sorted keys.
- `pairs_to_map(ps)` builds a map, so later pairs overwrite earlier keys.
- `zip_longest(a, b, fill)` pads the shorter list with `fill`.

## limits

map keys must be valid virex map keys. sorting in `pairs_from_map` uses the
native string sort, so mixed key types should be avoided.
