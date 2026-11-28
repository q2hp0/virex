# expression

pure-virex arithmetic expression evaluator. import with
`--include stdlib/expression/src` and `import "expression.vx";`.

the parser handles integers, variables, parentheses, unary signs and the
operators `+`, `-`, `*`, `/` and `%`. it uses a small recursive descent parser
and returns `0` for malformed input instead of throwing.

## functions

- `expr_eval(text, vars)` evaluates text using a map of variable names to
  values. unknown variables become `0`.
- `expr_eval_simple(text)` evaluates with an empty variable map.
- `expr_chars(text)` and the `expr_parse_*` helpers are exposed for callers
  that want to build their own parser flow.

## limits

division and modulo by zero leave the current value unchanged for that
operator. numbers are vm integers, so there is no floating point grammar and
large products can overflow.
