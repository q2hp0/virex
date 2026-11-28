# adler32

pure-virex adler32 checksum. import with `--include stdlib/adler32/src` and
`import "adler32.vx";`.

both rolling sums are reduced modulo 65521 after every byte, so the checksum
stays inside a normal vm integer.

## functions

- `adler32_value(text)` returns the unsigned checksum as an integer.
- `adler32_hex(value)` renders a checksum as eight lower case hex digits.
- `adler32_of(text)` combines both steps.
- `adler32_matches(text, expected)` compares case insensitively.

## limits

input is treated as raw string bytes. there is no streaming update across
separate buffers; callers should concatenate their data first.
