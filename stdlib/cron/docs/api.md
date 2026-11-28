# cron

pure-virex cron field matching. import with `--include stdlib/cron/src` and
`import "cron.vx";`.

expressions use five space separated fields for minute, hour, day of month,
month and weekday. weekday zero is sunday.

## functions

- `cron_fields(expression)` splits the expression into five fields.
- `cron_matches(expression, minute, hour, day, month, weekday)` checks one
  moment against all fields.
- `cron_describe(expression)` joins the fields back into one string.

each field accepts `*`, `?`, single values, inclusive ranges such as `1-5`,
lists such as `1,3,5`, and steps such as `*/15` or `1-10/2`.

## limits

this module checks moments; it does not compute the next run time. day of month
and weekday are both required to match rather than combined with cron's usual
either rule.
