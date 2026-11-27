# ranges

pure-virex helpers around the `a..b` range literal. import with
`--include stdlib/ranges/src` and `import "ranges.vx";`.

the literal is half open: `0..3` is `[0, 1, 2]`. these functions add stepping,
inclusive ends, descending walks and list slicing without new syntax.

## functions

- `rng_step(a, b, step)` walks from `a` towards `b` by `step`; `step == 0` gives `[]`.
- `rng_inclusive(a, b)` includes `b`; an empty list is returned when `b < a`.
- `rng_desc(a, b)` walks down from `a` to `b`, including `b`.
- `rng_take(xs, n)` returns the first `n` items, or all of `xs`.
- `rng_drop(xs, n)` returns everything after the first `n` items.
- `rng_chunk(xs, size)` splits `xs` into lists of at most `size`.
- `rng_enumerate(xs)` returns `[index, value]` pairs.

## limits

all helpers build new lists and copy their items. `rng_step` needs integer
arguments and a non-zero step to produce anything.
