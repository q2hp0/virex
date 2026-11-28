// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strconv"
)

func parse(label, text string) {
	n, err := strconv.Atoi(text)
	if err != nil {
		fmt.Printf("%s: %v\n", label, err)
		return
	}
	fmt.Printf("%s: %d\n", label, n)
}

func main() {
	parse("plain", "42")
	parse("signed", "-17")
	parse("plus", "+8")
	parse("zero", "0")
	parse("empty", "")
	parse("sign only", "-")
	parse("trailing", "12x")
	parse("space", " 12")
	parse("overflow", "99999999999999999999")
	parse("underflow", "-99999999999999999999")
	parse("max", "9223372036854775807")
	parse("min", "-9223372036854775808")

	n, err := strconv.Atoi("7")
	fmt.Println(n+1, err)

	var zero int
	zero, err = strconv.Atoi("bad")
	fmt.Println(zero, err)
}
