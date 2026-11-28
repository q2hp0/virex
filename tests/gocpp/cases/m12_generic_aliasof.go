// contributor: zenobiatranoss
package main

import "fmt"

type Point struct {
	X, Y int
}

type Line[T any] struct {
	A   Point
	B   Point
	Tag T
}

type Holder struct {
	L    Line[int]
	Name string
}

type Box[T any] struct {
	V T
}

type Wrapped[T any] Box[T]

func (w Wrapped[T]) Unwrap() T { return w.V }

type Outer[T any] struct {
	Inner Wrapped[T]
	Plain Box[int]
}

func main() {
	h := Holder{L: Line[int]{A: Point{1, 2}, B: Point{3, 4}, Tag: 9}, Name: "x"}
	fmt.Println(h.L.A.X, h.L.B.Y, h.L.Tag, h.Name)

	w := Wrapped[string]{V: "inner"}
	fmt.Println(w.Unwrap())
	o := Outer[int]{Inner: Wrapped[int]{V: 5}, Plain: Box[int]{V: 6}}
	fmt.Println(o.Inner.Unwrap(), o.Plain.V)
	fmt.Println(o)
}
