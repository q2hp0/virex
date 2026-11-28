// contributor: zenobiatranoss
package main

import "fmt"

type Box[T any] struct {
	V T
}

func (b Box[T]) Self() Box[T] { return b }

func (b *Box[T]) AddAll(vs ...T) {
	for _, v := range vs {
		b.V = v
	}
}

func (b Box[T]) Map(f func(T) T) Box[T] {
	return Box[T]{V: f(b.V)}
}

func Collect[T any](xs []Box[T]) []T {
	out := []T{}
	for _, x := range xs {
		out = append(out, x.V)
	}
	return out
}

func main() {
	b := Box[int]{V: 1}
	fmt.Println(b.Self().V)
	b.AddAll(5, 6, 7)
	fmt.Println(b.V)
	fmt.Println(b.Self().Map(func(v int) int { return v * 3 }).V)
	fmt.Println(Collect([]Box[int]{{V: 1}, {V: 2}, {V: 3}}))
	fmt.Println(Collect([]Box[string]{{V: "a"}, {V: "b"}}))
}
