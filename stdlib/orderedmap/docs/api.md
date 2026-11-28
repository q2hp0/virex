# orderedmap

pure-virex map with stable key order. import with
`--include stdlib/orderedmap/src` and `import "orderedmap.vx";`.

keys and values live in parallel lists. repeated writes keep the original key
position, while a new key appends at the end.

## functions

- `om_new()` builds an empty ordered map.
- `om_set(ordered, key, value)` inserts or replaces one entry.
- `om_get(ordered, key)` returns a value or `null`.
- `om_has(ordered, key)` checks presence.
- `om_remove(ordered, key)` drops one entry and keeps the remaining order.
- `om_keys`, `om_values` and `om_items` return fresh lists.
- `om_size(ordered)` counts entries.

## limits

lookups are linear because keys are stored in a list. this suits small maps
where output order matters more than lookup speed.
