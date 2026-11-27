# sets

pure-virex sets backed by the language map. import with
`--include stdlib/sets/src` and `import "sets.vx";`.

set values are map keys, so strings and integers work. record values are not
supported as keys here.

## functions

- `set_new()` returns an empty set.
- `set_from_list(xs)` builds a set, dropping duplicate items.
- `set_add(s, value)` adds a value and returns the set.
- `set_has(s, value)` reports membership.
- `set_remove(s, value)` removes a value and returns `1` if it was present.
- `set_size(s)` returns the number of members.
- `set_to_list(s)` returns sorted members, which makes printing stable.
- `set_copy(s)` builds a new set with the same members.
- `set_union`, `set_intersection`, `set_difference` and `set_symmetric_difference` return new sets.
- `set_is_subset(a, b)` reports whether every member of `a` is in `b`.
- `set_equal(a, b)` compares sizes and membership.

## limits

`set_to_list` relies on the native `sort`, so mixed key kinds are not a target.
the other functions work with any key kind the map builtin accepts.
