// contributor: zenobiatranoss
package main

import "fmt"

// variadic generic functions, recursion through a generic function, and a
// generic helper calling another generic helper.

func Join[T any](sep string, xs ...T) string {
	out := ""
	for i, x := range xs {
		if i > 0 {
			out += sep
		}
		out += fmt.Sprint(x)
	}
	return out
}

func Count[T comparable](xs []T, want T) int {
	n := 0
	for _, x := range xs {
		if x == want {
			n += 1
		}
	}
	return n
}

func Map[T any, R any](xs []T, f func(T) R) []R {
	out := make([]R, 0, len(xs))
	for _, x := range xs {
		out = append(out, f(x))
	}
	return out
}

func Filter[T any](xs []T, keep func(T) bool) []T {
	out := make([]T, 0, len(xs))
	for _, x := range xs {
		if keep(x) {
			out = append(out, x)
		}
	}
	return out
}

func Reverse[T any](xs []T) []T {
	out := make([]T, len(xs))
	for i, x := range xs {
		out[len(xs)-1-i] = x
	}
	return out
}

func SumSlice[T int | int64 | float64](xs []T) T {
	if len(xs) == 0 {
		var z T
		return z
	}
	return xs[0] + SumSlice(xs[1:])
}

func Repeat[T any](v T, n int) []T {
	out := make([]T, 0, n)
	for i := 0; i < n; i++ {
		out = append(out, v)
	}
	return out
}

func main() {
	fmt.Println(Join[int]("-", 1, 2, 3))
	fmt.Println(Join[string]("", "a", "b"))
	fmt.Println(Count([]string{"a", "b", "a"}, "a"))
	fmt.Println(Map([]int{1, 2, 3}, func(x int) string { return fmt.Sprint(x * x) }))
	fmt.Println(Filter([]int{1, 2, 3, 4}, func(x int) bool { return x%2 == 0 }))
	fmt.Println(Reverse([]string{"a", "b", "c"}))
	fmt.Println(SumSlice([]int{4, 5, 6}))
	fmt.Println(Repeat("x", 4))
	fmt.Println(Repeat(7, 3))
}
