// contributor: zenobiatranoss
package util

import (
	"fmt"

	_ "example.com/packages/side"
)

var Counter int

func init() {
	Counter = 10
	fmt.Println("util init", Counter)
}

type Point struct {
	X, Y int
}

func (p Point) Sum() int { return p.X + p.Y }

func (p *Point) Move(dx, dy int) {
	p.X += dx
	p.Y += dy
}

func New(x, y int) Point { return Point{X: x, Y: y} }

// generic helpers exercise type parameter renaming across the package linker.

func Sum[T int | int64 | float64](xs []T) T {
	var total T
	for _, x := range xs {
		total += x
	}
	return total
}

func Transform[T any, R any](xs []T, f func(T) R) []R {
	out := make([]R, 0, len(xs))
	for _, x := range xs {
		out = append(out, f(x))
	}
	return out
}

func MakeAdder[T int | int64](base T) func(T) T {
	return func(x T) T { return x + base }
}

// a generic type crosses the package boundary with its methods, which exercises
// the linker's type parameter scoping and the emitter's template naming.

type Stack[T any] struct {
	items []T
}

func NewStack[T any]() *Stack[T] {
	return &Stack[T]{}
}

func (s *Stack[T]) Push(v T) {
	s.items = append(s.items, v)
}

func (s *Stack[T]) Pop() (T, bool) {
	var zero T
	if len(s.items) == 0 {
		return zero, false
	}
	v := s.items[len(s.items)-1]
	s.items = s.items[:len(s.items)-1]
	return v, true
}

func (s *Stack[T]) Len() int { return len(s.items) }

