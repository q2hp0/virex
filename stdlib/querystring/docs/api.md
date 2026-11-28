# querystring

pure-virex query string helpers. import with
`--include stdlib/querystring/src` and `import "querystring.vx";`.

the host codec handles percent escapes. this module splits fields, decodes
plus as space, maps repeated keys and builds sorted query text.

## functions

- `qs_parse(text)` returns a map where a repeated key keeps its last value.
- `qs_parse_all(text)` returns a map of lists for repeated keys.
- `qs_encode(text)` and `qs_decode(text)` wrap the host codec plus conversion.
- `qs_get(params, key, fallback)` reads one value.
- `qs_has(params, key)` checks presence.
- `qs_keys(params)` returns sorted keys.
- `qs_build(params)` builds sorted text from a map.
- `qs_build_pairs(pairs)` builds text from a list of two item lists.

## limits

values are always converted with `str`, so nested values are not encoded as
json. an optional leading question mark is accepted when parsing and is not
added when building.
