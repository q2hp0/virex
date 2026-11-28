# canonicaljson

pure-virex canonical json encoding. import with
`--include stdlib/canonicaljson/src` and `import "canonicaljson.vx";`.

map keys are sorted recursively while list order is preserved. two values with
the same shape therefore produce the same text even if the host encoder saw
different insertion orders.

## functions

- `cjson_encode(value)` returns compact canonical text.
- `cjson_equal(left, right)` compares canonical text.
- `cjson_wrap(value)` decodes the canonical text back into a value.
- `cjson_kind(value)` reports the top level shape as text.

## limits

this is canonical layout, not a cryptographic signature scheme. numeric
formatting still follows the host encoder, so integers and reals are not
normalized into one shared form.
