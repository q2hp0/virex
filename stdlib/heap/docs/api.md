# heap

pure-virex binary min-heap values. import with `--include stdlib/heap/src` and
`import "heap.vx";`.

a heap is a `Heap` record with one list field. helpers mutate that list through
the record reference, so callers do not need to reassign the returned heap.
ordering uses the language `<` operator: numbers and strings work as keys, and
values that cannot be compared fail at the comparison just like `<` elsewhere.

## functions

- `heap_new()` returns an empty heap.
- `heap_from(xs)` builds a heap from a list.
- `heap_push(h, value)` inserts a value and returns `h`.
- `heap_peek(h)` returns the smallest value without removing it, or `null` when empty.
- `heap_pop(h)` removes and returns the smallest value, or `null` when empty.
- `heap_size(h)` and `heap_empty(h)` inspect the heap.
- `heap_clear(h)` removes every value and returns `h`.
- `heap_clone(h)` returns a separate heap with the same values.
- `heap_merge(h, other)` pushes every value from `other` into `h` and returns `h`.
- `heap_sorted(h)` returns a fresh list of all values in ascending order without changing `h`.

## limits

this is a plain record, not an opaque language type. caller code can reach into
`items` directly, so the heap invariant is a convention of this module. ties are
stable only insofar as `<` is false both ways; the heap does not promise a
particular order between equal values.
