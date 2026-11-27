# maps

pure-virex helpers for map work. import with `--include stdlib/maps/src` and
`import "maps.vx";`.

## functions

- `map_size(m)` returns the number of live keys.
- `map_get_or(m, key, fallback)` reads a key or returns `fallback`.
- `map_put_all(dst, src)` copies every pair from `src` into `dst` and returns `dst`.
- `map_copy(src)` builds a new map with the same pairs.
- `map_keys_sorted(m)` returns the keys sorted by `sort`.
- `map_values_sorted(m)` returns values in sorted-key order.
- `map_invert(m)` swaps keys and values; values must be usable as map keys.
- `map_has_all(m, ks)` reports whether every listed key exists.
- `map_delete_all(m, ks)` deletes the listed keys and returns how many were live.

## limits

`map_keys_sorted` uses the native `sort` helper, so it is meant for string keys
like the rest of this module. maps with mixed key kinds may still work in the
runtime but are not the target here.
