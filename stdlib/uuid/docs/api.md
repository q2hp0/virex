# uuid

pure-virex uuid helpers. parsing, normalization and byte conversion come from
the native primitives. import with `--include stdlib/uuid/src` and
`import "uuid.vx";`.

## functions

- `uuid_info(text)` returns a map with `text`, `version`, `variant`, `nil` and
  `bytes`, or `null` when the input is not a uuid.
- `uuid_is_valid(text)` checks syntax without throwing.
- `uuid_ver(text)` and `uuid_variant_of(text)` read parsed fields.
- `uuid_canonical(text)` returns the lowercase dashed form.
- `uuid_zero()` returns the nil uuid text.
- `uuid_field(text, key, fallback = null)` reads one parsed field safely.
- `uuid_is_nil(text)` reports the nil uuid without throwing.
- `uuid_equal(a, b)` compares canonical text; invalid input is not equal.
- `uuid_raw(text)` and `uuid_from_raw(bytes)` convert to and from a 16 byte
  string.
- `uuid_urn(text)` builds a `urn:uuid:` string, or `""` for invalid input.

## limits

the parser accepts hex with or without hyphens and optional surrounding
braces or whitespace. this module does not generate random uuids.
