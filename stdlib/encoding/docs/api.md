# encoding

pure-virex encoding recipes over the existing codec natives. import with
`--include stdlib/encoding/src` and `import "encoding.vx";`.

all functions take and return virex strings. the codecs operate on the bytes
of those strings, so callers should stick to ascii or latin-1 text here.

## functions

- `enc_base64(s)` and `dec_base64(s)` for padded base64.
- `enc_base64url(s)` and `dec_base64url(s)` for url safe base64 without padding.
- `enc_hex(s)` and `dec_hex(s)` for lowercase hexadecimal.
- `enc_url(s)` and `dec_url(s)` for percent encoding.
- `enc_base85(s)` and `dec_base85(s)` for btoa style base85.
- `enc_z85(s)` and `dec_z85(s)` for zeromq base85; input length must be a
  multiple of four.
- `enc_hexdump(s)` renders a classic address/hex/ascii dump.
- `enc_base64_nopad(s)` strips base64 padding.
- `enc_is_hex(s)` checks for hexadecimal digits only.

## limits

`enc_is_hex` is only a syntax check; the decoder still decides whether a
string can be decoded. malformed input may throw a native error.
