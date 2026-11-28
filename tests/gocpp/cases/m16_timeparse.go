// contributor: zenobiatranoss
package main

import (
	"fmt"
	"time"
)

func show(layout, value string) {
	t, err := time.Parse(layout, value)
	if err != nil {
		fmt.Printf("err=%v\n", err)
		return
	}
	fmt.Printf("%s\n", t.Format(time.RFC3339Nano))
	fmt.Printf("  unix=%d nsec=%d\n", t.Unix(), t.Nanosecond())
}

func showUnix(layout, value string) {
	t, err := time.Parse(layout, value)
	if err != nil {
		fmt.Printf("err=%v\n", err)
		return
	}
	fmt.Printf("unix=%d nsec=%d\n", t.Unix(), t.Nanosecond())
}

func main() {
	show("2006-01-02", "2024-03-15")
	show("2006-01-02 15:04:05", "2024-03-15 13:45:59")
	show("Jan _2 15:04:05", "Mar  5 01:02:03")
	show("02 Jan 06 15:04 MST", "15 Mar 24 13:45 UTC")
	show("Mon, 02 Jan 2006 15:04:05 MST", "Fri, 15 Mar 2024 13:45:05 GMT")
	show(time.RFC3339, "2024-03-15T13:45:05Z")
	// a numeric zone keeps the instant but formats as UTC (documented
	// deviation), so only the instant is compared here.
	showUnix(time.RFC3339, "2024-03-15T13:45:05+02:00")
	show(time.RFC3339Nano, "2024-03-15T13:45:05.123456789Z")
	show("3:04PM", "11:30PM")
	show("3:04PM", "12:30AM")
	show("2006-002", "2024-060")
	show("2006-002", "2024-366")
	show("2006-002", "2023-366")
	show("2006-01-02", "2024-02-29")
	show("2006-01-02", "2023-02-29")
	show("2006-01-02 15:04:05.000", "2024-03-15 13:45:05.250")
	show("2006-01-02 15:04:05.999", "2024-03-15 13:45:05.25")
	show("Monday, 02-Jan-06 15:04:05 MST", "Friday, 15-Mar-24 13:45:05 UTC")
	show("01/02/2006", "03/15/2024")
	show("__2 2006", " 60 2024")
	show(time.ANSIC, "Mon Jan  2 15:04:05 2006")

	// error paths
	show("2006-01-02", "2024-13-01")
	show("2006-01-02", "2024-02-30")
	show("2006-01-02", "2024-03-15extra")
	show("2006-01-02", "2024/03/15")
	show("15:04", "25:00")
	show("15:04", "12:60")
	show("Jan", "Foo")
	showUnix("2006-01-02T15:04:05Z07:00", "2024-03-15T13:45:05-07:30")

	// parse then arithmetic
	t, err := time.Parse("2006-01-02 15:04:05", "2020-02-29 23:59:59")
	if err != nil {
		fmt.Println("unexpected", err)
	} else {
		fmt.Println(t.Add(2 * time.Second).Format("2006-01-02 15:04:05"))
		fmt.Println(t.Year(), t.Month(), t.Day(), t.Hour(), t.Minute(),
			t.Second())
	}

	// ParseInLocation
	loc, lerr := time.ParseInLocation("2006-01-02 15:04:05",
		"2024-06-01 08:00:00", time.UTC)
	if lerr != nil {
		fmt.Println("loc err", lerr)
	} else {
		fmt.Println(loc.Format("2006-01-02 15:04:05 MST"))
		fmt.Println(loc.Unix())
	}
}
