# units

pure-virex unit recipes over the existing conversion natives. import with
`--include stdlib/units/src` and `import "units.vx";`.

all conversions are floating point. temperature conversions include their
offsets, so the native rules remain the source of truth.

## functions

- `unit_convert(value, from, to)` converts one value.
- `unit_all(value, from)` returns the value in every compatible unit.
- `unit_categories()` and `unit_names(category)` list what is available.
- `unit_category(unit)`, `unit_compatible(a, b)` and `unit_describe(unit)`
  inspect a unit name.
- `unit_in_category(unit, category)` is a readable category predicate.
- `unit_format(value, unit)` joins a value and unit name for display.
- `unit_total(values, from, to)` converts before summing.
- `unit_fit(value, from, candidates)` returns the first candidate whose value
  is at least one, or the last candidate when all are smaller.

## limits

unit names are matched by the native table and its aliases. unknown names make
the native functions throw. `unit_fit` uses the given order, so callers should
list candidates from large to small when that is the desired behaviour.
