# duration

pure-virex duration recipes over the native duration primitives. the unit is
integer milliseconds. import with `--include stdlib/duration/src` and
`import "duration.vx";`.

## functions

- `dur_parse(text)` accepts short units such as `1d 2h 30m` or an iso string.
- `dur_parse_iso(text)` requires the iso form.
- `dur_format(ms)` renders a short human readable form.
- `dur_iso(ms)` renders an iso 8601 duration.
- `dur_parts(ms)` and `dur_field(ms, key)` expose days, hours, minutes,
  seconds, milliseconds and the signed total.
- `dur_of(text)` parses and formats in one call.
- `dur_add`, `dur_sub`, `dur_neg` and `dur_scale` do integer arithmetic.
- `dur_clamp(ms, low, high)` bounds a value.
- `dur_is_zero(ms)`, `dur_seconds(ms)` and `dur_hms(ms)` are small helpers.

## limits

calendar months and years are not fixed durations. `dur_seconds` uses integer
division and truncates toward zero. negative durations are supported by the
parts and formatting helpers.
