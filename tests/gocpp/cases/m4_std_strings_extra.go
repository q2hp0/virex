// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strings"
)

func main() {
	fmt.Println(strings.Count("banana", "ana"))
	fmt.Println(strings.Count("aaa", "a"))
	fmt.Println(strings.Count("abc", ""))
	fmt.Println(strings.LastIndex("go gopher", "go"))
	fmt.Println(strings.Trim("  hi  ", " "))
	fmt.Println(strings.TrimLeft("xxhi xx", "x "))
	fmt.Println(strings.TrimRight("xxhi xx", "x "))
	fmt.Println(strings.SplitN("a,b,c,d", ",", 2))
	fmt.Println(strings.SplitN("a,b,c", ",", 0))
	fmt.Println(strings.ReplaceAll("a-b-c", "-", "+"))
}
