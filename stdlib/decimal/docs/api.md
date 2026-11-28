# decimal

pure-virex fixed scale decimal strings. import with
`--include stdlib/decimal/src` and `import "decimal.vx";`.

a decimal is a record with a whole part, a fraction part, a scale and a sign.
`scale` is the number of stored fraction digits, so `1.50` keeps its trailing
zero. arithmetic aligns the scales before adding or comparing.

## functions

- `dec_from(text)` parses an optional sign and decimal point. invalid text
  becomes zero instead of throwing.
- `dec_add(a, b)` and `dec_sub(a, b)` return a new decimal.
- `dec_neg(value)` flips the sign.
- `dec_cmp(a, b)` returns `-1`, `0` or `1`.
- `dec_to_string(value)` formats the value with its stored scale.
- `dec_to_float(value)` converts through the formatted string.

## limits

values are kept in signed integers, so very long strings can overflow the same
way other integer conversions do. there is no multiplication or division here.
