// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	s := []int{1, 2, 3, 4, 5}
	a := s[1:4]
	b := s[1:4:4]
	fmt.Println(a, len(a), cap(a))
	fmt.Println(b, len(b), cap(b))
	a[0] = 20
	fmt.Println(s, a, b)

	c := s[:2]
	d := s[3:]
	fmt.Println(c, len(c), cap(c))
	fmt.Println(d, len(d), cap(d))
}
