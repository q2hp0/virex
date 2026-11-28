// contributor: zenobiatranoss
package main

import "fmt"

// a generic function can be used as a value once its type arguments are given.
// the resulting value is an ordinary function of the substituted signature, so
// it can be stored, assigned to a typed variable, and passed around.

func Max[T int | int64](a, b T) T {
	if a > b {
		return a
	}
	return b
}

func Pair[A any, B any](a A, b B) string {
	return fmt.Sprint(a, b)
}

func First[T any](xs []T) T {
	return xs[0]
}

func Zero[T any](v T) T {
	var z T
	return z
}

func Double(x int) int {
	return x * 2
}

func Apply[T any, R any](f func(T) R, x T) R {
	return f(x)
}

func main() {
	f := Max[int]
	fmt.Println(f(3, 5))
	var g func(int, int) int = Max[int]
	fmt.Println(g(9, 2))

	p := Pair[int, string]
	fmt.Println(p(7, "x"))
	var q func(int, string) string = Pair[int, string]
	fmt.Println(q(1, "y"))

	h := First[string]
	fmt.Println(h([]string{"a", "b"}))
	var r func([]int) int = First[int]
	fmt.Println(r([]int{42}))

	z := Zero[[3]int]
	fmt.Println(z([3]int{1, 2, 3}))

	fmt.Println(Apply(Double, 21))
}
