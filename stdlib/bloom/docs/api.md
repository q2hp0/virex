# bloom

pure-virex bloom filter for strings. import with `--include stdlib/bloom/src`
and `import "bloom.vx";`.

three djb2 style hashes set bits in one list. a negative membership answer is
certain, while a positive answer means the value may have been added.

## functions

- `bloom_new(size)` builds a filter with at least eight bits.
- `bloom_add(filter, text)` sets the three hash positions.
- `bloom_has(filter, text)` checks all three positions.
- `bloom_count(filter)` counts set bits.
- `bloom_clear(filter)` resets every bit in place.

## limits

the hashes are simple and not cryptographic. small filters produce false
positives more often, and removing a single value is not supported because
bits may be shared.
