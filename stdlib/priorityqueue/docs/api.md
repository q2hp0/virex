# priorityqueue

pure-virex min priority queue. import with
`--include stdlib/priorityqueue/src` and `import "priorityqueue.vx";`.

entries are two item lists holding a numeric priority and a value. the heap
compares only the priority, so equal priorities keep their relative order more
often than not without promising a full stable sort.

## functions

- `pq_new()` builds an empty queue.
- `pq_push(queue, priority, value)` inserts one entry.
- `pq_peek(queue)` returns the smallest entry, or `null` when empty.
- `pq_pop(queue)` removes and returns the smallest entry, or `null`.
- `pq_size(queue)` and `pq_empty(queue)` report the current size.

## limits

priorities must be comparable numbers. the heap sifts with in place swaps, so
the queue it receives is modified and no separate copy is made.
