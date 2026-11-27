# interval

pure-virex inclusive integer intervals. import with
`--include stdlib/interval/src` and `import "interval.vx";`.

an interval is an `Interval` record with `lo` and `hi`. `interval_new` swaps
reversed bounds so callers never have to think about which end is smaller.
helpers return new values and do not mutate the record.

## functions

- `interval_new(a, b)` builds a normalized interval.
- `interval_lo(i)` and `interval_hi(i)` read the bounds.
- `interval_size(i)` returns the number of integers in the interval.
- `interval_contains(i, value)` checks membership.
- `interval_overlaps(a, b)` reports whether two intervals touch.
- `interval_intersection(a, b)` returns the shared interval or `null`.
- `interval_merge(a, b)` returns the joined interval or `null` when disjoint.
- `interval_clamp(i, value)` keeps a value inside the bounds.
- `interval_shift(i, amount)` moves both bounds.
- `interval_values(i)` returns a list of every integer in the interval.

## limits

these intervals are inclusive and integer-only. `interval_values` materializes
every number, so it is only useful for small ranges; membership and overlap
checks stay cheap for any bounds.
