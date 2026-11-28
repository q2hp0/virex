// contributor: zenobiatranoss
package main

import "fmt"

type Outer struct {
	In Inner
	N  int
}

type Inner struct {
	A int
}

type Alias Inner

func main() {
	o := Outer{In: Inner{7}, N: 2}
	fmt.Println(o)

	a := Alias{A: 9}
	fmt.Println(a)
}
