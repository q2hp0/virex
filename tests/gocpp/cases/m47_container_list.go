// contributor: zenobiatranoss
package main

import (
	"container/list"
	"fmt"
)

func main() {
	l := list.New()
	e1 := l.PushBack(1)
	l.PushFront(0)
	e3 := l.PushBack(3)
	l.InsertAfter(2, e1)
	l.Remove(e3)
	for e := l.Front(); e != nil; e = e.Next() {
		fmt.Println(e.Value)
	}
	fmt.Println(l.Len())
}
