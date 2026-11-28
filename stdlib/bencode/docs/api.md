# bencode

pure-virex bencode encoding for integers, byte strings, lists and maps. import
with `--include stdlib/bencode/src` and `import "bencode.vx";`.

map keys must be strings. encoded maps are sorted by key, while decoded maps
keep the key order given by the input for host rendering.

## functions

- `bc_encode(value)` renders a value as compact bencode text.
- `bc_decode(text)` returns a value, or `null` when the text is malformed or
  has trailing bytes.
- `bc_equal(left, right)` compares two values by their encoded text.
- `bc_parse_value(text, start)` returns `[value, next, ok]` for custom parsers.

## limits

there is no streaming decoder and no support for the bittorrent extension
dictionaries beyond plain string keys. integer values use the vm integer size,
so extremely large bencode integers are not supported.
