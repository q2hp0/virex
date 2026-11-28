// contributor: zenobiatranoss
package main

import "fmt"

type Box[T any] struct {
	V T
}

type Pair[A any, B any] struct {
	Left  A
	Right B
}

func Unwrap[T any](b Box[T]) T {
	return b.V
}

func Wrap[T any](v T) Box[T] {
	return Box[T]{V: v}
}

func MapBox[A any, B any](b Box[A], f func(A) B) Box[B] {
	return Box[B]{V: f(b.V)}
}

func Swap[A any, B any](p Pair[A, B]) Pair[B, A] {
	return Pair[B, A]{Left: p.Right, Right: p.Left}
}

func Sum(xs []Box[int]) int {
	total := 0
	for _, b := range xs {
		total += b.V
	}
	return total
}

func main() {
	inner := Box[int]{V: 5}
	outer := Box[Box[int]]{V: inner}
	fmt.Println(outer.V.V)
	outer.V.V = 9
	fmt.Println(Unwrap(outer.V))

	nested := Wrap(Wrap("deep"))
	fmt.Println(nested.V.V)

	fmt.Println(Unwrap(Wrap(42)))
	fmt.Println(Unwrap(Wrap(true)))

	doubled := MapBox(Box[int]{V: 6}, func(v int) int { return v * 2 })
	fmt.Println(doubled.V)

	labelled := MapBox(Box[int]{V: 7}, func(v int) string { return fmt.Sprint("n=", v) })
	fmt.Println(labelled.V)

	p := Pair[int, string]{Left: 1, Right: "x"}
	s := Swap(p)
	fmt.Println(s.Left, s.Right)

	pair := Pair[Box[int], Box[string]]{
		Left:  Box[int]{V: 3},
		Right: Box[string]{V: "z"},
	}
	fmt.Println(pair.Left.V, pair.Right.V)

	fmt.Println(Sum([]Box[int]{{V: 1}, {V: 2}, {V: 3}}))
}
