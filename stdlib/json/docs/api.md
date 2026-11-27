# json

pure-virex json recipes over the native decoder and encoder. import with
`--include stdlib/json/src` and `import "json.vx";`.

a path is a list of steps: strings select map fields and integers select list
positions. paths are passed as lists so mixed key types work without parsing.

## functions

- `json_parse(text)` decodes text into maps, lists and scalars.
- `json_string(value)` encodes a value as compact json.
- `json_get(value, path)` walks a path and throws when a step is missing.
- `json_has(value, path)` returns `1` or `0` without throwing.
- `json_get_or(value, path, fallback)` uses `fallback` on a missing path.
- `json_set(value, path, item)` writes one field or list slot and returns the
  root; intermediate steps must already exist.
- `json_keys(value)` and `json_values(value)` walk the top level in sorted key
  order.

## limits

`true` and `false` decode to `1` and `0`, because virex has no distinct boolean
type. `json_set` cannot create missing intermediate containers. numbers follow
the host decoder's integer and float rules.
