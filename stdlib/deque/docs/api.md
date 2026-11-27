# deque

pure-virex double-ended queue values. import with `--include stdlib/deque/src`
and `import "deque.vx";`.

a deque is a `Deque` record with an `items` list. helpers mutate that list
through the record reference, so callers do not need to reassign the returned
deque. front operations use the list head; back operations use the list tail.

## functions

- `deque_new()` returns an empty deque.
- `deque_from(xs)` builds a deque whose back is the last element of `xs`.
- `deque_push_front(d, value)` and `deque_push_back(d, value)` insert at either end and return `d`.
- `deque_pop_front(d)` and `deque_pop_back(d)` remove and return an end value, or `null` when empty.
- `deque_peek_front(d)` and `deque_peek_back(d)` read an end without removing it, or `null` when empty.
- `deque_size(d)` and `deque_empty(d)` inspect the deque.
- `deque_values(d)` returns a fresh list in front-to-back order.
- `deque_clear(d)` removes every value and returns `d`.

## limits

front operations shift the backing list, so repeated front inserts cost more
than back inserts. this is a plain record, not an opaque language type; caller
code can reach `items` directly, and the shape is a module convention.
