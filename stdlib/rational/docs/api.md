# rational

pure-virex rational numbers. import with `--include stdlib/rational/src` and
`import "rational.vx";`.

a rational is a record with a numerator and a positive denominator. every
constructor reduces by the greatest common divisor and moves a negative sign to
the numerator, so `rat_make(2, 4)` and `rat_make(-2, -4)` print the same value.

## functions

- `rat_make(num, den)` builds a reduced rational. a zero denominator becomes
  `0/1` instead of throwing.
- `rat_from(value)` turns an integer into `value/1`.
- `rat_add`, `rat_sub`, `rat_mul` and `rat_div` return new reduced records.
  division by zero returns `null`.
- `rat_cmp(a, b)` returns `-1`, `0` or `1` using cross multiplication.
- `rat_equal(a, b)` is the comparison shortcut.
- `rat_to_string(value)` prints `num/den`, or just `num` when the denominator
  is one.
- `rat_to_float(value)` converts through a real division.

## limits

intermediate products can overflow the vm integer range for large numerators.
there is no simplification of repeating decimals, because nothing is converted
to a floating point value until `rat_to_float`.
