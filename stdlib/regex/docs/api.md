# regex

pure-virex regex recipes over the posix regex natives. import with
`--include stdlib/regex/src` and `import "regex.vx";`.

## functions

- `rx_valid(pattern, flags = 0)` checks a pattern without throwing.
- `rx_match(pattern, subject, flags = 0)` tests for a match.
- `rx_find(pattern, subject, flags = 0)` returns the first match map or `null`.
- `rx_find_all(pattern, subject, flags = 0)` returns a list of match maps.
- `rx_replace(pattern, subject, replacement, flags = 0)` expands `$0` to `$9`
  in the replacement.
- `rx_split(pattern, subject, flags = 0)` splits on matches.
- `rx_escape(text)` escapes regex metacharacters.
- `rx_text`, `rx_start`, `rx_end` and `rx_groups` read a match map safely.
- `rx_group(found, index)` and `rx_has_group(found, index)` read a capture.
- `rx_count(found)` and `rx_first_text(found)` work on match lists.

flags are the native bits: `1` is case insensitive and `2` makes dot and
character classes respect newlines.

## limits

patterns use posix extended regular expressions. match maps contain nine group
slots even when the pattern has fewer captures. the native layer caps pattern
and subject sizes but has no hard execution time or step budget, so untrusted
patterns remain risky.
