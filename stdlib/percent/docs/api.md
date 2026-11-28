# percent

pure-virex percentage helpers using integer arithmetic. import with
`--include stdlib/percent/src` and `import "percent.vx";`.

percentage values are stored in hundredths of a percent, so `1250` means
`12.50%`. formatting truncates extra digits rather than rounding.

## functions

- `pct_of(part, total)` returns what share a part represents.
- `pct_part(percent, total)` applies a percentage to a total.
- `pct_change(old, value)` returns the change between two values.
- `pct_clamp(value)` keeps a value between zero and one hundred percent.
- `pct_scale(value, places)` divides by the formatting divisor.
- `pct_format(value, places)` renders a value with up to two decimals.

## limits

division by zero returns zero. values that overflow a vm integer are not
handled specially, and the fixed two decimal storage cannot express smaller
fractions.
