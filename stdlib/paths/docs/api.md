# paths

pure-virex path recipes over the existing `basename`, `dirname`, `extension`,
`stem`, `normalize_path` and `path_join` natives. import with
`--include stdlib/paths/src` and `import "paths.vx";`.

all functions are string based and use posix separators. no filesystem access
is needed, so the module works with every sandbox policy.

## functions

- `path_is_abs(p)` is `1` when `p` begins with `/`.
- `path_parts(p)` normalizes `p` and returns its components, keeping `..`.
- `path_join_all(parts)` joins a list of components, or returns `""` for `[]`.
- `path_with_name(p, name)` replaces the last component of `p`.
- `path_change_ext(p, ext)` replaces an extension; `""` removes it and the
  leading dot is optional.
- `path_depth(p)` counts components after normalization.
- `path_common_prefix(a, b)` returns shared directories, with `/` for a shared
  absolute root.
- `path_is_within(child, parent)` checks containment without allowing `..`.
- `path_relative(from, to)` builds a directory to directory relative path.

## limits

`path_relative` returns `""` when one input is absolute and the other is not,
or when an input still has a leading `..` component. it returns `"."` for the
same directory. inputs are treated as directories; use `dirname` for file
paths. windows drive letters are not handled.
