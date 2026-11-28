# bigint

pure-virex arbitrary precision integers stored as canonical decimal strings.
import with `--include stdlib/bigint/src` and `import "bigint.vx";`.

every digit operation is done one character at a time, so values can be much
larger than a vm integer. a number is kept as optional minus sign followed by
digits without leading zeroes.

## functions

- `bi_norm(value)` canonicalizes decimal text.
- `bi_cmp(left, right)` returns -1, 0 or 1.
- `bi_add`, `bi_sub`, `bi_mul`, `bi_div` and `bi_mod` do signed arithmetic.
- `bi_divmod(left, right)` returns `[quotient, remainder]` in one pass.
- `bi_abs(value)` and `bi_neg(value)` handle the sign.
- `bi_pow(base, exponent)` repeats multiplication for a non negative exponent.

## limits

long division subtracts one digit at a time, so dividing by a small number is
fine but dividing by a huge number is slow. a zero divisor returns
`["0", "0"]` instead of throwing. negative exponents return `0`, and large
exponents are slow because multiplication is grade school.
