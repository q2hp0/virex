# glob

pure-virex glob recipes over the native matcher and filter. import with
`--include stdlib/glob/src` and `import "glob.vx";`.

## functions

- `glob_is(pattern, text)` matches a whole string with `*`, `?` and classes.
- `glob_select(pattern, items)` filters a list of strings.
- `glob_except(pattern, items)` keeps the non-matching items.
- `glob_first(pattern, items)`, `glob_count(pattern, items)` and
  `glob_any(pattern, items)` are convenience queries.
- `glob_quote(text)` escapes glob metacharacters for a literal pattern.
- `glob_has_wildcard(pattern)` checks for unescaped magic.
- `glob_extension(text)` returns the suffix after the final dot.

## limits

matching is whole-string, not path component aware, so `*` may span `/`. this
module does not list files. the native `glob_files` helper is separately gated
by `allow_fs_read` and is not wrapped here.
