// contributor: zenobiatranoss
package main

import (
	"fmt"

	"example.com/initorder/a"
	"example.com/initorder/b"
	"example.com/initorder/c"
)

var V = a.V + b.V + c.V

func init() {
	V += 7
	fmt.Println("main init", V)
}

func main() {
	fmt.Println("a", a.V, "b", b.V, "c", c.V, "main", V)
}
