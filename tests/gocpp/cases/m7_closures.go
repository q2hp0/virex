// contributor: zenobiatranoss
package main

import "fmt"

func makeCounter() func() int {
	n := 0
	return func() int {
		n++
		return n
	}
}

func makeAdder(base int) func(int) int {
	return func(x int) int { return base + x }
}

func apply(f func(int) int, x int) int {
	return f(x)
}

func main() {
	c := makeCounter()
	fmt.Println(c(), c(), c())
	d := makeCounter()
	fmt.Println(d(), c())

	double := func(x int) int { return x * 2 }
	fmt.Println(apply(double, 21))

	sum := 0
	add := func(x int) {
		sum += x
	}
	add(3)
	add(4)
	fmt.Println(sum)

	fmt.Println(makeAdder(3)(4))

	total := 0
	accumulate := func(x int) {
		total += x
	}
	accumulate(5)
	accumulate(6)
	fmt.Println(total)
}
