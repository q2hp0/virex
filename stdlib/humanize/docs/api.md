# humanize

pure-virex human readable formatting. import with
`--include stdlib/humanize/src` and `import "humanize.vx";`.

these helpers only shape strings and numbers, so no host bindings are needed.
rounding for byte sizes and percentages drops tiny fractions after one decimal.

## functions

- `hum_bytes(count)` formats a count with binary unit names such as `KiB`.
- `hum_count(value)` groups decimal digits with commas and keeps a minus sign.
- `hum_percent(part, total)` returns a percentage with up to one decimal.
- `hum_plural(count, singular, plural)` picks a word form.
- `hum_clock(seconds)` formats a non negative count as `hh:mm:ss`.

## limits

byte sizes use powers of 1024, not powers of 1000. the clock helper does not
wrap after a day and clamps negative input to zero.
