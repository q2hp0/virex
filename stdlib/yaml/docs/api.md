# yaml

pure-virex reader for a small yaml subset. import with
`--include stdlib/yaml/src` and `import "yaml.vx";`.

the reader understands nested maps, scalar values and lists of scalars.
scalars are converted from `true`, `false`, `null`, `~` and plain integers;
everything else stays a string with optional quotes removed.

## functions

- `yaml_parse(text)` returns a map built from indentation.
- `yaml_get(root, path)` reads a nested map value by list of keys.
- `yaml_to_string(value)` wraps the host json encoder for inspection.

## limits

this is not a full yaml parser. there are no anchors, multiline scalars,
inline collections, duplicate key checks or typed tags. indentation must use
spaces because tabs are not counted.
