// contributor: zenobiatranoss
package main

import "fmt"

func grow(s []int) []int {
	s = append(s, 4, 5, 6)
	s = append(s, 7)
	return s
}

func main() {
	s := make([]int, 1, 1)
	t := s
	s = append(s, 2)
	fmt.Println(s, len(s), cap(s))
	fmt.Println(t, len(t), cap(t))

	u := grow(s)
	fmt.Println(u, len(u), cap(u))

	extra := []int{8, 9}
	v := append(u, extra...)
	fmt.Println(v, len(v), cap(v))

	dst := make([]int, 3)
	n := copy(dst, v)
	fmt.Println(dst, n)

	m := make([]int, 2)
	fmt.Println(copy(m, extra), m)
}
