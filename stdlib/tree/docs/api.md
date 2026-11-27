# tree

pure-virex binary search trees over ordinary records. import with
`--include stdlib/tree/src` and `import "tree.vx";`.

a tree is a `Tree` record with a `root` node and a cached `size`. nodes hold a
key, a value and two child nodes. helpers mutate the tree through its reference,
so callers do not reassign the returned tree.

## functions

- `tree_new()` builds an empty tree.
- `tree_insert(t, key, value)` inserts or replaces a key and returns `t`.
- `tree_set(t, key, value)` is an alias for insert.
- `tree_has(t, key)` and `tree_get(t, key)` look up a key; a miss returns `0` or `null`.
- `tree_size(t)` and `tree_empty(t)` inspect the cached size.
- `tree_min(t)` and `tree_max(t)` return boundary keys, or `null` when empty.
- `tree_keys(t)` and `tree_values(t)` return fresh lists in sorted key order.

## limits

keys are compared with `<` and `==`, so numbers and strings work, but mixed
types can fail the same way other comparisons do. a stored `null` value is
indistinguishable from a miss with `tree_get`, so use `tree_has` when that
matters. this tree is deliberately small: it has no delete or balancing.
