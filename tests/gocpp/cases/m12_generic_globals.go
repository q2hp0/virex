// contributor: zenobiatranoss
package main

import "fmt"

type Box[T any] struct {
	V T
}

var global = Box[int]{V: 10}
var zero Box[string]

type Op func(Box[int]) Box[int]

func apply(o Op, b Box[int]) Box[int] { return o(b) }

func main() {
	fmt.Println(global.V)
	fmt.Println(zero.V == "")
	global.V = 20
	fmt.Println(global.V)
	o := Op(func(b Box[int]) Box[int] { return Box[int]{V: b.V + 1} })
	fmt.Println(apply(o, global).V)
}
