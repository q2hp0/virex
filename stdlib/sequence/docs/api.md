# sequence

pure-virex list building and slicing helpers. import with
`--include stdlib/sequence/src` and `import "sequence.vx";`.

every helper returns a fresh list. callers can keep using their input after a
take, drop, zip or cycle.

## functions

- `seq_range(start, end, step)` counts toward the end, exclusive.
- `seq_repeat(value, count)` builds a list of one repeated value.
- `seq_zip(left, right)` pairs values until the shorter list ends.
- `seq_enumerate(values)` pairs each index with its value.
- `seq_take(values, count)` and `seq_drop(values, count)` slice from either
  end.
- `seq_cycle(values, count)` repeats a list and truncates it to `count`.

## limits

a zero step produces an empty range rather than looping forever. negative
steps count downward and still stop before the end value.
