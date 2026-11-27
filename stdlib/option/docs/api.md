# option

pure-virex optional values. import with `--include stdlib/option/src` and
`import "option.vx";`.

an option is an `Option` record with a `some` flag and a `value` field. it is a
small alternative to scattered null checks when a function may not have a
result. helpers do not throw.

## functions

- `some(value)` and `none()` build options.
- `is_some(o)` and `is_none(o)` inspect the flag.
- `value_or(o, fallback)` returns the value or the fallback.
- `unwrap_or_null(o)` returns the value or `null`.
- `option_map(o, f)` transforms a present value.
- `and_then(o, f)` chains a function that returns another option.
- `filter(o, pred)` keeps a value only when the predicate accepts it.
- `option_flatten(o)` removes one option layer.
- `to_list(o)` returns `[value]` or `[]`.
- `from_index(xs, index)` and `from_map(m, key)` turn failed lookups into `none()`.

## limits

this module uses the same record shape everywhere, so caller code can read
`some` and `value` directly. the prefix on `option_map` and `option_flatten`
avoids clashing with existing builtins. the type does not enforce that a
`none()` value has a null payload, so build options with the helpers.
