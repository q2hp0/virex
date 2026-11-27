# validation

pure-virex validation recipes over the existing host validators. import with
`--include stdlib/validation/src` and `import "validation.vx";`.

every check returns `1` for valid input and `0` otherwise, so results can be
printed, stored in a map or combined with logical operators.

## functions

- `valid_email`, `valid_domain`, `valid_ipv4`, `valid_ipv6` and `valid_mac`.
- `valid_url`, `valid_luhn`, `valid_iban`, `valid_isbn10` and `valid_isbn13`.
- `valid_utf8(s)` checks that a string is well formed utf-8.
- `valid_report(email, host, ip, card)` returns a map of four named checks.
- `valid_all(results)` and `valid_any(results)` combine a map of `1/0` results.
- `valid_require(ok, message)` throws `message` when `ok` is false.

## limits

the rules come from the host validators, not from this module. validation is
syntax and checksum based; it does not prove that an email address or host is
reachable.
