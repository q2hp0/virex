// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sort"
)

type Vec[T any] []T

func (v Vec[T]) Len() int {
	return len(v)
}

func (v Vec[T]) At(i int) T {
	return v[i]
}

func (v *Vec[T]) Push(x T) {
	*v = append(*v, x)
}

func (v Vec[T]) Total(f func(T) int) int {
	sum := 0
	for _, item := range v {
		sum += f(item)
	}
	return sum
}

type Set[T comparable] map[T]bool

func (s Set[T]) Add(x T) {
	s[x] = true
}

func (s Set[T]) Has(x T) bool {
	return s[x]
}

func (s Set[T]) Size() int {
	return len(s)
}

func main() {
	var v Vec[int]
	v.Push(3)
	v.Push(1)
	v.Push(2)
	fmt.Println(v.Len())
	fmt.Println(v.At(0), v.At(1), v.At(2))
	fmt.Println(v.Total(func(x int) int { return x }))
	sort.Ints(v)
	fmt.Println(v)

	words := Vec[string]{"b", "a"}
	words.Push("c")
	fmt.Println(words.Len())
	fmt.Println(words.At(0), words.At(2))

	s := Set[string]{}
	s.Add("x")
	s.Add("y")
	s.Add("x")
	fmt.Println(s.Size())
	fmt.Println(s.Has("x"), s.Has("z"))

	nums := Set[int]{1: true, 2: true}
	nums.Add(3)
	fmt.Println(nums.Size())
	fmt.Println(nums.Has(2), nums.Has(9))
}
