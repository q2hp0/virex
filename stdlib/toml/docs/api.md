# toml

pure-virex toml recipes over the native parser and writer. import with
`--include stdlib/toml/src` and `import "toml.vx";`.

## functions

- `toml_load(text)` parses a document into a map.
- `toml_dump(value)` renders a map back to toml text.
- `toml_has_path(value, path)` checks a dotted string or list path.
- `toml_path_get(value, path, fallback = null)` reads a path with a fallback.
- `toml_text`, `toml_int` and `toml_flag` read typed values with fallbacks.
- `toml_keys(value)` returns sorted top-level keys.
- `toml_section(value, name)` returns a table or an empty map.
- `toml_merge(a, b)` performs a shallow top-level merge.

## limits

the native parser covers the common toml subset: tables, dotted keys, strings,
integers, floats, booleans and arrays. date and time values are not decoded.
`toml_merge` is shallow, so nested tables are replaced rather than merged.
