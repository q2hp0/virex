# cache

pure-virex least-recently-used cache values. import with
`--include stdlib/cache/src` and `import "cache.vx";`.

a cache is a `Cache` record with a values map, an order list and an integer
limit. the least recently used key sits at the front of `order`; reads and
writes move a key to the back. helpers mutate the record through its reference.

## functions

- `cache_new(limit)` returns an empty cache. use a positive limit.
- `cache_set(c, key, value)` stores a value, refreshes recency and evicts the oldest key when the limit is exceeded.
- `cache_get(c, key)` returns the value and refreshes recency, or `null` on a miss.
- `cache_has(c, key)` checks membership without changing recency.
- `cache_delete(c, key)` removes a key and returns its old value, or `null` on a miss.
- `cache_size(c)` returns the number of stored keys.
- `cache_keys(c)` returns a fresh list from least to most recently used.
- `cache_clear(c)` removes every entry and returns `c`.

## limits

a non-positive limit makes `cache_set` a no-op, which keeps the invariant that
the order list never holds a key that is absent from the values map. keys must
be usable as map keys. the eviction check runs after each insert, so a positive
limit keeps at most that many values.
