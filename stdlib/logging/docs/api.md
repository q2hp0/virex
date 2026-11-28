# logging

pure-virex leveled logging. import with `--include stdlib/logging/src` and
`import "logging.vx";`.

a logger stores formatted lines in a list. a message is kept only when its
level is at least the logger threshold, where debug is zero and error is three.

## functions

- `log_new(level)` builds a logger with a numeric threshold.
- `log_set_level(logger, level)` changes the threshold.
- `log_write(logger, name, message)` writes one named level and returns `1`
  when it was kept.
- `log_debug`, `log_info`, `log_warn` and `log_error` are shortcuts.
- `log_count(logger)` and `log_lines(logger)` inspect stored messages.
- `log_last(logger)` returns the newest line or `null`.
- `log_clear(logger)` removes all lines.

## limits

unknown level names are treated as info. the logger only stores text: it does
not write to a file or consult the host log configuration.
