// contributor: zenobiatranoss
package main

import (
	. "example.com/dotimport/sub"
	. "fmt"
	. "os"
	. "strings"
	. "time"
)

func main() {
	Println(Sum(K, 5))
	p := Pair{A: 1, B: 2}
	Println(p.A + p.B)
	Println(ToUpper("ok"))

	var d Duration = Second
	Println(int64(d / Second))

	var t Time
	s := t.String
	Println(len(s()) > 0)

	iz := Time.IsZero
	Println(iz(t))

	println(DevNull != "")
}
