// contributor: zenobiatranoss
package main

import (
	"fmt"
	"time"
)

func main() {
	fmt.Println(int64(time.Nanosecond), int64(time.Microsecond),
		int64(time.Millisecond), int64(time.Second), int64(time.Minute),
		int64(time.Hour))

	t := time.Unix(1700000000, 123456789).UTC()
	fmt.Println(t.Format(time.RFC3339))
	fmt.Println(t.Format(time.RFC3339Nano))
	fmt.Println(t.Format(time.DateTime), t.Format(time.DateOnly), t.Format(time.TimeOnly))
	fmt.Println(t.Format(time.ANSIC))
	fmt.Println(t.Format(time.RFC1123))
	fmt.Println(t.Format(time.Kitchen))
	fmt.Println(t)
	fmt.Println(t.Unix(), t.UnixMilli(), t.UnixMicro(), t.UnixNano())
	fmt.Println(t.Year(), t.YearDay(), t.Month(), t.Day(), t.Weekday())
	fmt.Println(t.Hour(), t.Minute(), t.Second(), t.Nanosecond())

	d := time.Date(2020, time.March, 4, 5, 6, 7, 123456789, time.UTC)
	fmt.Println(d.Format(time.RFC3339Nano))
	fmt.Println(d.Sub(t) > 0, d.After(t), t.Before(d), d.Equal(d), d.IsZero())
	h, m, s := d.Clock()
	fmt.Println(h, m, s)
	y, mo, day := d.Date()
	fmt.Println(y, mo, day)

	var zero time.Time
	fmt.Println(zero.IsZero(), zero)
	fmt.Println(zero.Format(time.RFC3339))

	fmt.Println(t.Add(90 * time.Second).Format(time.DateTime))
	fmt.Println(t.Add(-time.Hour).Format(time.DateTime))
	fmt.Println(t.Round(time.Second).Format(time.RFC3339Nano))
	fmt.Println(t.Truncate(time.Minute).Format(time.RFC3339Nano))

	dur := 90*time.Minute + 1500*time.Millisecond
	fmt.Println(dur)
	fmt.Println(dur.Hours(), dur.Minutes(), dur.Seconds())
	fmt.Println(dur.Milliseconds(), dur.Microseconds(), dur.Nanoseconds())
	fmt.Println(dur.Round(time.Second), dur.Truncate(time.Minute))
	fmt.Println((-1500 * time.Millisecond).Round(time.Second))
	fmt.Println((-400 * time.Millisecond).Round(time.Second))
	fmt.Println((-1500 * time.Millisecond).Truncate(time.Second))
	fmt.Println((2 * time.Hour).Abs(), (-2 * time.Hour).Abs())

	for _, s := range []string{"0", "1ns", "1500ms", "-2.5s",
		"1h2m3.004005006s", "1.5h"} {
		v, err := time.ParseDuration(s)
		fmt.Println(v, err)
	}
	for _, s := range []string{"", "10", "1x", "1h30"} {
		v, err := time.ParseDuration(s)
		fmt.Println(v, err)
	}

	fmt.Println(time.Since(time.Now().Add(-time.Second)) > 0)
	fmt.Println(time.Until(time.Now().Add(time.Hour)) > 0)
}
