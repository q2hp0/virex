# jsonpointer

pure-virex json pointer helpers. import with
`--include stdlib/jsonpointer/src` and `import "jsonpointer.vx";`.

pointers are slash separated strings. `~1` stands for a slash and `~0` stands
for a tilde inside a token. digit tokens become list indexes.

## functions

- `ptr_parse(text)` splits and unescapes a pointer.
- `ptr_get(root, parts)` reads a nested value or `null`.
- `ptr_has(root, parts)` checks whether a nested value exists.
- `ptr_set(root, parts, value)` replaces a nested value and returns the root.
- `ptr_string(value)` wraps the host json encoder.

## limits

`ptr_set` does not create missing intermediate containers. a list index past
the end throws from the host list store, so callers should use `ptr_has` before
writing when the shape is uncertain.
