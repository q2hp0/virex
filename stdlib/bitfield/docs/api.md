# bitfield

pure-virex bit helpers on one integer. import with
`--include stdlib/bitfield/src` and `import "bitfield.vx";`.

bit zero is the least significant bit. all helpers work with the vm integer,
so they are useful for flags and compact masks rather than arbitrary precision
bitsets.

## functions

- `bf_get(value, index)` returns one bit.
- `bf_set(value, index, on)` sets or clears one bit.
- `bf_toggle(value, index)` flips one bit.
- `bf_count(value)` counts set bits in the low 32 bits.
- `bf_mask(width)` builds a low bit mask.
- `bf_to_list(value, width)` and `bf_from_list(bits)` convert between an
  integer and a list of low-to-high bits.

## limits

negative indexes are ignored and return the original value where applicable.
a width of 32 or more makes `bf_mask` return `-1`, matching the signed integer
range instead of pretending there are more bits.
