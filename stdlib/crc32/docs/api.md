# crc32

pure-virex crc32 over string bytes. import with `--include stdlib/crc32/src`
and `import "crc32.vx";`.

the reflected polynomial `0xedb88320` matches the checksum used by zip and
png files. every byte is processed directly, so no host checksum call is
involved.

## functions

- `crc_value(text)` returns the unsigned checksum as an integer.
- `crc_hex(value)` renders a checksum as eight lower case hex digits.
- `crc32_of(text)` combines both steps.
- `crc32_matches(text, expected)` compares a checksum case insensitively.

## limits

input is treated as raw bytes from the string. there is no streaming update
across separate buffers; callers should concatenate their data first.
