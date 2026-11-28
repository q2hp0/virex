// contributor: zenobiatranoss
package main

import "fmt"

type Base struct {
	ID int
}

func (b Base) Describe() string { return fmt.Sprint("base ", b.ID) }

type Wrapper[T any] struct {
	Base
	Value T
}

type Cache[K comparable, V any] map[K]V

func (c Cache[K, V]) Get(k K) V {
	return c[k]
}

func (c Cache[K, V]) Put(k K, v V) {
	c[k] = v
}

type List[T any] struct {
	Head T
	Tail []T
}

func (l List[T]) All() []T {
	out := []T{l.Head}
	return append(out, l.Tail...)
}

func NewList[T any](head T, tail ...T) List[T] {
	return List[T]{Head: head, Tail: tail}
}

func main() {
	w := Wrapper[int]{Base: Base{ID: 7}, Value: 3}
	fmt.Println(w.ID, w.Describe(), w.Value)

	c := Cache[string, int]{}
	c.Put("a", 1)
	c.Put("b", 2)
	fmt.Println(c.Get("a"), c.Get("b"), len(c))

	l := NewList(1, 2, 3)
	fmt.Println(l.All())
	s := NewList("x", "y")
	fmt.Println(s.All())
	fmt.Println(len(s.All()))
}
