# calendar

pure-virex gregorian calendar arithmetic. import with
`--include stdlib/calendar/src` and `import "calendar.vx";`.

dates are plain integer triples and ordinals count days from `0001-01-01`, so
the module never reads the host clock. leap years follow the gregorian rule.

## functions

- `cal_leap(year)` reports leap years.
- `cal_days_in_month(year, month)` returns the month length, or zero for an
  invalid month.
- `cal_valid(year, month, day)` checks a date.
- `cal_day_of_year(year, month, day)` returns a one based ordinal inside the
  year, or -1 for an invalid date.
- `cal_to_ordinal` and `cal_from_ordinal` convert between dates and day counts.
- `cal_add_days(year, month, day, count)` shifts a date by whole days.
- `cal_diff_days(...)` returns the absolute distance between two dates.

## limits

years before 1 are invalid. finding a year from an ordinal scans forward one
year at a time, which is fine for ordinary dates but slow for very large
values. there is no timezone or clock support.
