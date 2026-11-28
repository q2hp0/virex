// contributor: zenobiatranoss
package main

import "fmt"

type Node[T any] struct {
	Value T
	Next  *Node[T]
}

func (n *Node[T]) Len() int {
	count := 0
	for cur := n; cur != nil; cur = cur.Next {
		count += 1
	}
	return count
}

func (n *Node[T]) Push(v T) *Node[T] {
	return &Node[T]{Value: v, Next: n}
}

type Tree[T any] struct {
	Left  *Tree[T]
	Right *Tree[T]
	Value T
}

func (t *Tree[T]) Sum(f func(T) int) int {
	if t == nil {
		return 0
	}
	return f(t.Value) + t.Left.Sum(f) + t.Right.Sum(f)
}

func main() {
	var head *Node[int]
	for i := 0; i < 4; i++ {
		head = head.Push(i * 10)
	}
	fmt.Println(head.Len())
	for cur := head; cur != nil; cur = cur.Next {
		fmt.Println(cur.Value)
	}

	words := &Node[string]{Value: "a"}
	words = words.Push("b")
	words = words.Push("c")
	fmt.Println(words.Len())
	fmt.Println(words.Value, words.Next.Value, words.Next.Next.Value)

	t := &Tree[int]{
		Value: 1,
		Left:  &Tree[int]{Value: 2},
		Right: &Tree[int]{Value: 3, Left: &Tree[int]{Value: 4}},
	}
	fmt.Println(t.Sum(func(v int) int { return v }))
	fmt.Println(t.Sum(func(v int) int { return v * v }))
}
