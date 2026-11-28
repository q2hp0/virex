# ring

pure-virex fixed capacity ring buffers. import with `--include stdlib/ring/src`
and `import "ring.vx";`.

a ring stores values in a list that stops growing at its capacity. the head
points at the oldest value, and pushes after that overwrite it. helpers mutate
the record through its reference.

## functions

- `ring_new(limit)` builds a ring with at least one slot.
- `ring_push(r, value)` appends a value, overwriting the oldest one when full.
- `ring_pop(r)` removes and returns the oldest value, or `null` when empty.
- `ring_peek(r)` returns the oldest value without removing it.
- `ring_values(r)` returns a fresh list in oldest to newest order.
- `ring_size(r)` and `ring_capacity(r)` report usage and capacity.
- `ring_empty(r)` and `ring_full(r)` test the two boundary states.
- `ring_clear(r)` removes all values and resets the head.

## limits

a `null` value is indistinguishable from an empty ring with `ring_pop`, so use
`ring_empty` when that matters. the capacity is fixed at construction time.
