// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strconv"
)

func main() {
	fmt.Println(strconv.Itoa(7))
	a, err := strconv.Atoi("99")
	fmt.Println(a, err == nil)
	b, err2 := strconv.ParseBool("true")
	fmt.Println(b, err2 == nil)
	fmt.Println(strconv.FormatBool(false))
	qi := strconv.Quote
	fmt.Println(qi("a\nb"))
	pf := strconv.ParseInt
	n, err3 := pf("ff", 16, 64)
	fmt.Println(n, err3 == nil)
}
