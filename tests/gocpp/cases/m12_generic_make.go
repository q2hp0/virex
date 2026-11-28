// contributor: zenobiatranoss
package main

import "fmt"

// make and new accept an instantiated generic type, and a value can be
// converted between a named generic container and its underlying type. a
// recursive non-struct generic type becomes a nominal template wrapper so it
// can hold itself.

type Vec[T any] []T

type L[T any] []L[T]

type Box[T any] struct {
	V T
}

type ErrList[T any] []T

func (e ErrList[T]) Error() string {
	return fmt.Sprintf("errlen=%d", len(e))
}

func Sum(v Vec[int]) int {
	s := 0
	for _, x := range v {
		s += x
	}
	return s
}

func main() {
	v := make(Vec[int], 3)
	v[0] = 4
	v[1] = 5
	v[2] = 6
	fmt.Println(v, Sum(v))
	fmt.Println(len(v), cap(v) >= len(v))

	b := new(Box[int])
	b.V = 9
	fmt.Println(b.V)

	raw := []int{7, 8}
	w := Vec[int](raw)
	fmt.Println(w, Sum(w))
	back := []int(w)
	fmt.Println(back)

	outer := L[int]([]L[int]{L[int]{}, L[int]{}})
	fmt.Println(len(outer), len(outer[0]), len(outer[1]))
	outer = append(outer, L[int]{})
	fmt.Println(len(outer))

	made := make(L[int], 2)
	fmt.Println(len(made), len(made[0]), len(made[1]))

	var err error = ErrList[int]{1, 2}
	fmt.Println(err)
}
