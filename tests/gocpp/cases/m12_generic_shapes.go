// contributor: zenobiatranoss
package main

import "fmt"

// type parameters may appear inside every composite type shape the compiler
// supports: slices, arrays, maps, pointers, functions, and channels.

func Double[T int | int64](xs []T) []T {
	out := make([]T, 0, len(xs))
	for _, x := range xs {
		out = append(out, x+x)
	}
	return out
}

func Keys[K comparable, V any](m map[K]V) []K {
	out := make([]K, 0, len(m))
	for k := range m {
		out = append(out, k)
	}
	return out
}

func Lookup[K comparable, V any](m map[K]V, k K) (V, bool) {
	v, ok := m[k]
	return v, ok
}

func Deref[T any](p *T) T {
	return *p
}

func Apply[T any, R any](f func(T) R, x T) R {
	return f(x)
}

func Send[T any](ch chan T, v T) {
	ch <- v
}

func Recv[T any](ch chan T) T {
	return <-ch
}

func Pair[T any, U any](a T, b U) string {
	return fmt.Sprint(a) + "/" + fmt.Sprint(b)
}

func Total[T int | int64](xs [3]T) T {
	return xs[0] + xs[1] + xs[2]
}

func main() {
	fmt.Println(Double([]int{1, 2, 3}))
	fmt.Println(Keys(map[string]int{"only": 1}))
	v, ok := Lookup(map[string]int{"a": 7}, "a")
	fmt.Println(v, ok)
	_, ok = Lookup(map[string]int{"a": 7}, "b")
	fmt.Println(ok)
	n := 41
	fmt.Println(Deref(&n))
	fmt.Println(Apply(func(x int) string { return fmt.Sprint(x * 2) }, 21))
	ch := make(chan string, 1)
	Send(ch, "hi")
	fmt.Println(Recv(ch))
	fmt.Println(Pair(1, "one"))
	fmt.Println(Pair("two", 2.5))
	fmt.Println(Total([3]int{1, 2, 3}))
}
