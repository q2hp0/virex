# roman

pure-virex roman numerals for 1 through 3999. import with
`--include stdlib/roman/src` and `import "roman.vx";`.

conversion walks a descending table that includes subtractive forms such as
`CM` and `IV`, so one pass handles both additive and subtractive notation.

## functions

- `roman_from(value)` formats a number, or returns an empty string outside the
  supported range.
- `roman_parse(text)` reads upper case text and returns `-1` for invalid input.
- `roman_valid(text)` reports whether a string round trips cleanly.
- `roman_add(left, right)` parses two numerals and formats the sum.

## limits

the parser upper cases its input, but it only accepts canonical forms. `IIII`
is rejected because converting it back would produce `IV`. values above 3999
have no single roman representation in this module.
