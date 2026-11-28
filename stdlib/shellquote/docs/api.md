# shellquote

pure-virex shell argument quoting. import with
`--include stdlib/shellquote/src` and `import "shellquote.vx";`.

arguments made only of safe characters pass through unchanged. everything else
is wrapped in double quotes with backslash, double quote, dollar and backtick
escaped.

## functions

- `shq_quote(value)` returns one quoted argument.
- `shq_join(values)` quotes a list of arguments and joins them with spaces.
- `shq_is_safe(value)` reports whether a value needs quoting.
- `shq_double(value)` applies double quote escaping directly.

## limits

this is simple posix quoting for command line display and common shells. it is
not a full shell parser, and it does not escape newlines or control bytes.
