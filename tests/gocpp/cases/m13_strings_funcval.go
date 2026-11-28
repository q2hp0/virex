// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strings"
)

func apply1(f func(string) string, s string) string { return f(s) }
func apply2(f func(string, string) bool, a, b string) bool { return f(a, b) }

func main() {
	fmt.Println(apply1(strings.ToUpper, "abc"))
	fmt.Println(apply1(strings.TrimSpace, "  hi  "))
	fmt.Println(apply2(strings.HasPrefix, "foobar", "foo"))
	fmt.Println(strings.Join(strings.Fields("a  b c"), "-"))
	rp := strings.Repeat
	fmt.Println(rp("z", 4))
}
