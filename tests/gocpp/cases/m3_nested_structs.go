// contributor: zenobiatranoss
package main

import "fmt"

type Inner struct {
	A int
	B string
}

type Outer struct {
	In   Inner
	N    int
	Name string
}

func main() {
	o := Outer{In: Inner{A: 7, B: "x"}, N: 2, Name: "o"}
	fmt.Println(o)
	fmt.Println(o.In.A, o.In.B)

	var zero Outer
	fmt.Println(zero)

	o.In.A = 9
	fmt.Println(o)

	inners := []Inner{{1, "p"}, {A: 2}}
	fmt.Println(inners)

	arr := [2]Outer{{In: Inner{3, "q"}, N: 4, Name: "a"}, {N: 5}}
	fmt.Println(arr)
}
