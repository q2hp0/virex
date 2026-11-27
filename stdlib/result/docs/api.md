# result

pure-virex result values, built from a plain record. import with
`--include stdlib/result/src` and `import "result.vx";`.

a result is either `ok(value)` or `err(error)`. the error can be a string, an
error object from a native call, or any other value.

## functions

- `ok(v)` builds a success; `err(e)` builds a failure.
- `is_ok(r)` and `is_err(r)` inspect the variant.
- `value_or(r, fallback)` reads the value or returns `fallback`.
- `error_or(r, fallback)` reads the error or returns `fallback`.
- `unwrap(r)` returns the value or rethrows the stored error.
- `map_ok(r, f)` transforms a success and leaves a failure alone.
- `map_err(r, f)` transforms a failure and leaves a success alone.
- `and_then(r, f)` calls `f` with a success value; `f` must return another result.
- `from_try(f)` turns a throwing callback into a result, catching language throws and native errors.

## limits

`and_then` callback functions must return a result, not a bare value. this module
does not add syntax for `?`-style propagation; it is a plain library type.
