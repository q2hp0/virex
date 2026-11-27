# lists

pure-virex helpers for list work. import with `--include stdlib/lists/src` and
`import "lists.vx";`.

## functions

- `list_map(xs, f)` builds a new list from `f(x)` for every item.
- `list_filter(xs, pred)` keeps the items where `pred(x)` is true.
- `list_reduce(xs, acc, f)` folds left with `acc = f(acc, x)`.
- `list_any(xs, pred)` returns `1` when at least one item matches, else `0`.
- `list_all(xs, pred)` returns `1` when every item matches, else `0`.
- `list_count(xs, pred)` counts matching items.
- `list_flatten(rows)` joins one level of nested lists into a new list.
- `list_range(n)` returns `[0, 1, ..., n-1]`.
- `list_repeat(value, n)` returns a new list with `n` copies of `value`.

## limits

`list_flatten` is deliberately one level deep, so a nested list inside a row
stays nested. these helpers copy into new lists and never mutate their input.
