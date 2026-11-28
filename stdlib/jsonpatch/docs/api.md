# jsonpatch

pure-virex json patch helpers. import with `--include stdlib/jsonpatch/src`
and `import "jsonpatch.vx";`.

paths are slash separated strings. string segments select map fields and
numeric segments select list slots. the host decodes and encodes json.

## functions

- `jp_parse(text)` and `jp_string(value)` wrap the host json codec.
- `jp_path(text)` turns a slash path into a list of keys and indexes.
- `jp_get(root, path)` reads a nested value.
- `jp_add(root, path, value)` sets a field or inserts into a list.
- `jp_set(root, path, value)` replaces an existing field or list slot.
- `jp_remove(root, path)` drops a field or list slot.
- `jp_op(kind, path, value)` builds one operation record.
- `jp_apply(root, operations)` applies `add`, `replace` and `remove` operations
  in order.

## limits

operations on maps rebuild the map without the removed key, so `jp_apply`
returns the current root rather than relying on an in place delete. unknown
operation names are ignored, and list indexes past the end append on add.
