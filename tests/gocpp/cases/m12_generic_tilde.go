// contributor: zenobiatranoss
package main

import "fmt"

// a type parameter constrained by a single approximate composite term behaves
// like that composite inside the body: range, index, len, cap, append, and map
// writes all use the promised shape. defined types with the same underlying
// type are accepted too.

type Ints []int

type Scores map[string]int

func Sum[T ~[]int](xs T) int {
	s := 0
	for _, x := range xs {
		s += x
	}
	return s
}

func Add[T ~[]int](xs T, v int) T {
	return append(xs, v)
}

func Get[T ~[]int](xs T, i int) int {
	return xs[i]
}

func Stats[T ~[]int](xs T) (int, int) {
	return len(xs), cap(xs)
}

func Total[T ~map[string]int](m T) int {
	s := 0
	for _, v := range m {
		s += v
	}
	return s
}

func Set[T ~map[string]int](m T, k string, v int) {
	m[k] = v
}

func Get2[T ~map[string]int](m T, k string) int {
	return m[k]
}

func Drop[T ~map[string]int](m T, k string) {
	delete(m, k)
}

func New[T any](v T) *T {
	p := new(T)
	*p = v
	return p
}

func main() {
	a := Add(Ints{1, 2}, 3)
	fmt.Println(a, Get(a, 1), Sum(a))
	n, c := Stats(a)
	fmt.Println(n, c >= n)
	fmt.Println(Sum([]int{4, 5}))

	m := Scores{}
	Set(m, "x", 5)
	Set(m, "y", 7)
	fmt.Println(Get2(m, "x"), Total(m), m["y"])

	nums := map[string]int{"a": 1, "b": 2}
	Set(nums, "c", 3)
	Drop(nums, "a")
	fmt.Println(Get2(nums, "c"), Total(nums), len(nums))

	p := New(42)
	fmt.Println(*p, *New("hi"))
}
