# sorting

pure-virex sorting helpers built on first-class functions. import with
`--include stdlib/sorting/src` and `import "sorting.vx";`.

`less(a, b)` must be true when `a` belongs before `b`. every function here is
stable, so items that compare equal keep their input order.

## functions

- `sort_by(xs, less)` returns a new sorted list and leaves `xs` alone.
- `sort_in_place(xs, less)` overwrites `xs` with the sorted order and returns it.
- `min_by(xs, less)` returns the smallest item, or `null` for an empty list.
- `max_by(xs, less)` returns the largest item, or `null` for an empty list.
- `is_sorted_by(xs, less)` returns `1` when the list is already ordered.
- `reverse_copy(xs)` returns a new list in reverse order.
- `binary_search_by(xs, key, less)` returns an index or `-1`; `xs` must already be sorted by `less`.

## limits

`sort_by` is stable insertion sort, so it is `o(n^2)`. that is a fair trade for
small and medium lists and a comparator that can be any virex function. use the
native `sort` builtin for large plain lists of strings or numbers.
