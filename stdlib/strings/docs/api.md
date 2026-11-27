# strings

pure-virex helpers built on the language builtins and the core `split`/`join`
natives. import with `--include stdlib/strings/src` and `import "strings.vx";`.

## functions

- `str_words(s)` returns a list of non-empty fields split on ascii whitespace.
- `str_lines(s)` returns a list of non-empty newline-separated lines.
- `str_join_lines(lines)` joins a list with `\n`.
- `str_count(s, needle)` counts non-overlapping matches; an empty needle counts as zero.
- `str_reverse(s)` reverses bytes, so it is exact for ascii only.
- `str_pad_left(s, width, fill)` pads on the left using the first byte of `fill`.
- `str_pad_right(s, width, fill)` pads on the right using the first byte of `fill`.
- `str_capitalize(s)` uppercases the first byte and keeps the rest.
- `str_is_blank(s)` reports whether `trim(s)` is empty.

## limits

these helpers are byte-oriented because virex strings are byte strings. utf-8
input will not decode into runes here; use the native text module when rune
behavior matters.
