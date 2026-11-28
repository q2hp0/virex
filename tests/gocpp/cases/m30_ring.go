// contributor: zenobiatranoss
package main

import (
	"container/ring"
	"fmt"
)

func main() {
	r := ring.New(3)
	fmt.Println(r.Len())
	for i := 1; i <= 3; i++ {
		r.Value = i
		r = r.Next()
	}
	r.Do(func(v any) {
		fmt.Println(v)
	})
	fmt.Println(r.Value, r.Next().Value, r.Next().Next().Value)
	r = r.Move(1)
	fmt.Println(r.Value)
	r = r.Move(-1)
	fmt.Println(r.Value)
	fmt.Println(r.Next() == r.Move(1))

	s := ring.New(2)
	s.Value = 10
	s.Next().Value = 20
	r.Link(s)
	fmt.Println(r.Len())
	r.Do(func(v any) {
		fmt.Print(v, " ")
	})
	fmt.Println()

	u := r.Unlink(2)
	fmt.Println(r.Len(), u.Len())
	fmt.Println(r.Value, r.Next().Value, r.Next().Next().Value)
	fmt.Println(u.Value, u.Next().Value)

	empty := ring.New(0)
	fmt.Println(empty == nil, empty.Len())
	if empty != nil {
		fmt.Println("bad")
	}
}
