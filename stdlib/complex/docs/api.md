# complex

pure-virex complex numbers. import with `--include stdlib/complex/src` and
`import "complex.vx";`.

a complex value is a record with `re` and `im` fields. all arithmetic returns
fresh records, so input values are never mutated.

## functions

- `cx_make(re, im)` builds a value and `cx_from_real(value)` sets `im` to zero.
- `cx_add`, `cx_sub` and `cx_mul` implement the usual complex operations.
- `cx_conjugate(value)` flips the imaginary sign.
- `cx_scale(value, factor)` multiplies both parts.
- `cx_abs2(value)` returns the squared magnitude without a square root.
- `cx_equal(a, b)` compares both parts exactly.
- `cx_to_string(value)` prints `re+imi` or `re-imi`.

## limits

there is no complex division, polar form or magnitude square root here. values
use the same numeric type as the vm, so integer inputs stay integer until a
real value is supplied.
