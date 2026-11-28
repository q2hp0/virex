# properties

pure-virex properties files. import with `--include stdlib/properties/src`
and `import "properties.vx";`.

comments start with `#` or `!`, keys may be separated from values with `=` or
`:`, and whitespace around both sides is trimmed. a line with no separator
becomes a key with an empty value.

## functions

- `prop_parse(text)` reads properties into a map.
- `prop_get(params, key, fallback)` reads one value.
- `prop_has(params, key)` checks presence.
- `prop_keys(params)` returns sorted keys.
- `prop_to_string(params)` serializes a map as sorted `key=value` lines.
- `prop_merge(base, extra)` overlays one map on another.

## limits

there is no continuation line support, unicode escape decoding or section
handling. duplicate keys keep the last value, and serialization writes the
`=` separator for every entry.
