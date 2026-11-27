# time

pure-virex helpers over the existing epoch and duration natives. import with
`--include stdlib/time/src` and `import "time.vx";`.

all constructors and helpers use utc. no function in this module reads the
clock, so tests can pass a fixed epoch and stay reproducible. epochs are
seconds since the unix epoch; durations are milliseconds.

## constructors and shifts

- `time_epoch(year, month, day, hour, minute, second)` builds an epoch.
- `time_date_epoch(year, month, day)` builds midnight of a date.
- `time_shift_seconds(epoch, n)`, `time_shift_minutes`, `time_shift_hours` and
  `time_shift_days` move an epoch by a signed amount.

## inspection

- `time_parts_utc(epoch)` and `time_field(epoch, key)` read broken down parts.
- `time_day_number(epoch)` floors to whole utc days; 1969-12-31 is `-1`.
- `time_start_of_day`, `time_start_of_month` and `time_start_of_year` truncate.
- `time_days_between(from, to)` and `time_same_day(a, b)` compare days.
- `time_weekday_name`, `time_month_name`, `time_date`, `time_clock` and
  `time_iso_utc` render text.
- `time_is_leap(year)` and `time_is_weekend(epoch)` answer simple predicates.

## weekdays

- `time_next_weekday(epoch)` keeps the clock part and moves off a weekend.
- `time_add_business_days(epoch, days)` counts monday to friday and returns
  midnight of the resulting day. negative values walk backwards.

## durations

- `time_hms(ms)` renders `[-]hh:mm:ss` from a millisecond duration.
- `time_elapsed_ms(start_ms, end_ms)` subtracts two instants.
- `time_until_ms(target_ms, now_ms)` clamps the remaining time at zero.

## limits

month and day values follow the host `time_from_parts` validation. local time
zones and daylight saving are not handled by these helpers; call the `time_*`
natives directly with a `0` utc flag when local time is needed.
