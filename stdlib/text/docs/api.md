# text

pure-virex text helpers for ascii prose. import with
`--include stdlib/text/src` and `import "text.vx";`.

case conversion is done by byte wise replacement over the latin alphabet, so
non-ascii letters are left untouched. lengths are byte counts.

## functions

- `txt_lower(s)` and `txt_upper(s)` fold ascii letters.
- `txt_words(s)` splits on ascii whitespace and drops empty fields.
- `txt_starts_with(s, prefix)` and `txt_ends_with(s, suffix)` compare bytes.
- `txt_repeat(s, n)` concatenates `s` `n` times.
- `txt_truncate(s, width, suffix)` fits `s` into `width` bytes including the
  suffix.
- `txt_wrap(s, width)` breaks words into lines of at most `width` bytes.
- `txt_capitalize(s)` uppercases the first byte and lowercases the rest.
- `txt_snake(s)`, `txt_kebab(s)` and `txt_camel(s)` convert word separators.

## limits

there is no unicode case folding, grapheme awareness or word breaking for
non-ascii scripts. use the `text_utf8_*` natives when code point counts matter.
