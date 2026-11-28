// contributor: zenobiatranoss
package main

import "fmt"

func square(x int) int { return x * x }
func negate(x int) int  { return -x }

func compose(f, g func(int) int) func(int) int {
	return func(x int) int { return f(g(x)) }
}

func main() {
	var f func(int) int
	fmt.Println(f == nil)

	f = square
	fmt.Println(f(5))
	f = negate
	fmt.Println(f(5))

	g := compose(square, negate)
	fmt.Println(g(3))

	ops := []func(int) int{square, negate}
	for _, op := range ops {
		fmt.Println(op(4))
	}
}
