# morse

pure-virex morse code helpers using the international table. import with
`--include stdlib/morse/src` and `import "morse.vx";`.

letters, digits and a few punctuation marks are supported. a space is encoded
as `/` so a message stays on one line.

## functions

- `morse_encode(text)` returns code groups joined by spaces.
- `morse_decode(text)` turns code groups back into text.
- `morse_is_code(code)` reports whether a code is in the table.
- `morse_table()` and `morse_reverse()` expose the lookup maps.

## limits

unknown symbols are skipped while encoding and become `?` while decoding.
there is no prosign support, no letter separators inside a code group and no
case distinction.
