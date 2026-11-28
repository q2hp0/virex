# cli

pure-virex command line parsing. import with `--include stdlib/cli/src` and
`import "cli.vx";`.

the parser takes the argument list including the program name at index zero.
a list of value flag names tells it which long options consume the next argument.

## functions

- `cli_parse(argv, value_flags)` returns a parsed record.
- `cli_option(parsed, name)` returns a long option value or `null`.
- `cli_flag(parsed, name)` returns a flag value or `0`.
- `cli_has_option(parsed, name)` and `cli_has_flag(parsed, name)` check presence.
- `cli_positional(parsed, index)` returns one positional argument or `null`.
- `cli_count(parsed)` counts positional arguments.
- `cli_order(parsed)` lists option names in first-seen order.

## limits

long options accept `--name=value` or, for a declared value flag,
`--name value`. short flags are single letters after one dash. everything after
`--` is positional, including text that starts with a dash.
