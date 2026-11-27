# bits

pure-virex bit helpers over the existing native bit operations. import with
`--include stdlib/bits/src` and `import "bits.vx";`.

values are vm integers, so all shifts and masks use the signed 64 bit word
size. flag helpers are ordinary integer operations with readable names.

## functions

- `bit_count`, `bit_leading_zeros` and `bit_trailing_zeros` inspect words.
- `bit_rotl` and `bit_rotr` rotate a word.
- `bit_get`, `bit_set`, `bit_clear` and `bit_toggle` work on one bit index.
- `bit_swap16`, `bit_swap32` and `bit_swap64` reverse byte order.
- `bit_mask(width)` builds a run of `width` low ones, capped at 63 bits.
- `bit_has_flag`, `bit_add_flag`, `bit_remove_flag` and `bit_flip_flag` work
  with mask sets.
- `bit_is_power_of_two(x)` and `bit_next_power_of_two(x)` round powers.
- `bit_reverse8(x)` reverses the low eight bits.

## limits

`bit_next_power_of_two` can overflow silently for values near the top of the
signed range. `bit_mask` deliberately stops at 63 bits to avoid a shift by the
word size.
