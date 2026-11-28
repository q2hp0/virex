// contributor: zenobiatranoss
package main

import (
	"container/list"
	"fmt"
)

func main() {
	l := list.New()
	fmt.Println("len:", l.Len(), "front nil:", l.Front() == nil, "back nil:", l.Back() == nil)

	a := l.PushBack(1)
	b := l.PushBack("two")
	c := l.PushFront(0)
	fmt.Println("len:", l.Len())
	fmt.Println("front:", l.Front().Value, "back:", l.Back().Value)
	fmt.Println("a:", a.Value, "b:", b.Value, "c:", c.Value)

	for e := l.Front(); e != nil; e = e.Next() {
		fmt.Print(e.Value, " ")
	}
	fmt.Println()

	for e := l.Back(); e != nil; e = e.Prev() {
		fmt.Print(e.Value, " ")
	}
	fmt.Println()

	d := l.InsertAfter(2.5, a)
	e := l.InsertBefore("start", c)
	fmt.Println("insert:", d.Value, e.Value, "len:", l.Len())

	b.Value = "TWO"
	fmt.Println("set:", b.Value)

	removed := l.Remove(d)
	fmt.Println("removed:", removed, "len:", l.Len(), "d next nil:", d.Next() == nil)

	l.MoveToFront(b)
	fmt.Println("move front:", l.Front().Value)
	l.MoveToBack(c)
	fmt.Println("move back:", l.Back().Value)

	l.MoveBefore(b, c)
	for x := l.Front(); x != nil; x = x.Next() {
		fmt.Print(x.Value, " ")
	}
	fmt.Println()

	other := list.New()
	other.PushBack(10)
	other.PushBack(11)
	l.PushBackList(other)
	l.PushFrontList(other)
	fmt.Println("after lists len:", l.Len())

	empty := list.New()
	empty.PushBack("gone")
	fmt.Println("remove:", empty.Remove(empty.Front()), "len:", empty.Len())
	fmt.Println("init:", empty.Init().Len())

	var direct list.List
	direct.PushBack("v")
	fmt.Println("direct:", direct.Len(), direct.Front().Value)
}
