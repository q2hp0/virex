# union find

pure-virex disjoint sets with path compression and rank. import with
`--include stdlib/unionfind/src` and `import "unionfind.vx";`.

items are indexes from `0` to `count - 1`. a set is an ordinary record, and
`uf_union` mutates it through its reference. every root is the representative
of one component.

## functions

- `uf_new(count)` builds `count` singleton components.
- `uf_find(set, item)` returns the representative of an item.
- `uf_union(set, left, right)` joins two components and returns `1` when the
  components were different.
- `uf_connected(set, left, right)` reports whether two items share a root.
- `uf_size(set)` returns the number of items.
- `uf_roots(set)` returns a root for every item, after compression.
- `uf_groups(set)` returns a map from root string to a list of member indexes.

## limits

items must be valid indexes. roots are used as map keys through `str`, so group
keys are strings even though the roots themselves are numbers.
