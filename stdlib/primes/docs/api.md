# primes

pure-virex prime helpers using trial division. import with
`--include stdlib/primes/src` and `import "primes.vx";`.

the divisor loop stops when its square passes the remaining value, which keeps
the common cases small without a sieve table.

## functions

- `pr_is_prime(value)` reports whether an integer is prime.
- `pr_first(count)` lists the first `count` primes.
- `pr_up_to(limit)` lists primes through a limit, inclusive.
- `pr_factor(value)` lists prime factors with multiplicity.
- `pr_next(value)` returns the next prime after a value.

## limits

trial division is not the fastest choice for very large numbers, and results
can overflow if a requested count is enormous. values below two are not prime
and have no factors in this module.
