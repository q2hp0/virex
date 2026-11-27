# queues

pure-virex queue and stack values. import with `--include stdlib/queues/src`
and `import "queues.vx";`.

both types are records, so helpers can mutate them in place through their
fields. the queue keeps a head index instead of deleting from the front of a
list, so enqueue and dequeue are constant time apart from occasional cleanup.
popping from an empty queue or stack returns `null`.

## queue functions

- `queue_new()` returns an empty queue.
- `queue_from(xs)` builds a queue from a list.
- `queue_push(q, value)` appends a value and returns `q`.
- `queue_pop(q)` removes and returns the oldest value.
- `queue_peek(q)` returns the oldest value without removing it.
- `queue_size(q)` and `queue_empty(q)` inspect the queue.

## stack functions

- `stack_new()` returns an empty stack.
- `stack_from(xs)` builds a stack from a list.
- `stack_push(s, value)` pushes a value and returns `s`.
- `stack_pop(s)` removes and returns the newest value.
- `stack_peek(s)` returns the newest value without removing it.
- `stack_size(s)` and `stack_empty(s)` inspect the stack.

## limits

these are plain records, not opaque language types. caller code can reach into
`items` and `head` directly, so the invariants are a convention of this module.
the queue compacts consumed entries when they pass 32 items and half the list.
