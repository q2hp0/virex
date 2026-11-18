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

