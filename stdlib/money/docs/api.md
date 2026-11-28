# money

pure-virex money values kept as integer minor units. import with
`--include stdlib/money/src` and `import "money.vx";`.

a value records its amount, currency code and decimal scale. amounts stay
exact for integers that fit the vm range.

## functions

- `money_new(amount, code, scale)` builds a value from minor units.
- `money_from_major(major, code, scale)` scales a whole amount up.
- `money_add`, `money_sub` and `money_neg` do arithmetic and align scales for
  matching currencies.
- `money_sum(values, code, scale)` totals a list.
- `money_of_bps(value, basis_points)` takes a fraction in hundredths of a
  percent.
- `money_format(value)` renders `CODE 12.34` with a leading minus when needed.
- `money_major` and `money_minor` split an amount around the decimal point.

## limits

adding different currencies returns the left value instead of guessing an
exchange rate. converting to a smaller scale truncates rather than rounds.
