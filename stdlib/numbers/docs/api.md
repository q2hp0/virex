# numbers

pure-virex number helpers built on the language builtins. import with
`--include stdlib/numbers/src` and `import "numbers.vx";`.

## functions

- `num_clamp(x, lo, hi)` keeps `x` inside the closed interval.
- `num_sign(x)` returns `-1`, `0` or `1`.
- `num_gcd(a, b)` returns the greatest common divisor, always non-negative.
- `num_lcm(a, b)` returns the least common multiple, or `0` if either input is zero.
- `num_pow(base, exponent)` raises an integer to a non-negative integer power; a negative exponent returns `0`.
- `num_sum(xs)` and `num_product(xs)` fold a list.
- `num_average(xs)` returns a real, or `0` for an empty list.
- `num_min(xs)` and `num_max(xs)` return the item or `null` for an empty list.

## limits

the integer helpers assume integer arguments, matching the builtins they call.
`num_pow` is integer exponentiation only; use the builtin `pow` for real powers.
