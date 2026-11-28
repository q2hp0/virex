# stack

pure-virex stacks built on a list. import with `--include stdlib/stack/src`
and `import "stack.vx";`.

the top of the stack is the end of the list. pushes append one value and pops
return `null` when the stack is empty, so there is no separate error path.

## functions

- `stack_new()` builds an empty stack and `stack_from(xs)` seeds one from a
  list.
- `stack_push(stack, value)` appends a value and returns the stack.
- `stack_pop(stack)` removes and returns the top value, or `null`.
- `stack_peek(stack)` reads the top without removing it.
- `stack_size(stack)` and `stack_empty(stack)` report the current size.
- `stack_clear(stack)` empties the stack in place.
- `stack_to_list(stack)` returns a fresh copy of the stored values.

## limits

the stack holds the same values as the host list and does not copy nested
lists or maps. it is a plain data structure with no concurrency guarantees.
