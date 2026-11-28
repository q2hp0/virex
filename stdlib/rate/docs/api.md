# rate

pure-virex token bucket rate limiting. import with `--include stdlib/rate/src`
and `import "rate.vx";`.

callers pass the current time on every operation, so the module stays
deterministic and does not need a clock binding.

## functions

- `rate_new(capacity, interval)` builds a full bucket that refills one token
  per interval.
- `rate_allow(bucket, now)` spends one token when available.
- `rate_take(bucket, now, cost)` spends several tokens.
- `rate_tokens(bucket, now)` refills and returns the current token count.

## limits

time values use the same integer unit as the caller's clock. a backwards time
jump resets the last refill point instead of adding tokens.
