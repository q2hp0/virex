// contributor: zenobiatranoss
package main

import "fmt"

// generic functions infer their type arguments from ordinary calls and accept
// explicit ones written as f[T](...).

func Add[T int | int64 | float64](a, b T) T {
	return a + b
}

func Max[T int | int64 | float64 | string](a, b T) T {
	if a > b {
		return a
	}
	return b
}

func Zero[T any]() T {
	var z T
	return z
}

func First[T any](xs []T) T {
	if len(xs) == 0 {
		var z T
		return z
	}
	return xs[0]
}

func Last[T any](xs []T) T {
	return xs[len(xs)-1]
}

func main() {
	fmt.Println(Add(2, 3))
	fmt.Println(Add(1.5, 2.5))
	fmt.Println(Add[int64](10, 20))
	fmt.Println(Max(3, 9))
	fmt.Println(Max("apple", "pear"))
	fmt.Println(Zero[int]())
	fmt.Println(Zero[string]())
	fmt.Println(Zero[bool]())
	fmt.Println(First([]string{"a", "b"}))
	fmt.Println(Last([]int{4, 5, 6}))
	fmt.Println(First([]float64{}))
}
