// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	s := []int{1, 2, 3}
	fmt.Println(s, len(s), cap(s))
	fmt.Println(s[0], s[2])
	s[1] = 20
	fmt.Println(s)

	var empty []int
	fmt.Println(empty, len(empty), cap(empty), empty == nil)

	z := make([]int, 3)
	fmt.Println(z, len(z), cap(z))

	w := make([]int, 2, 5)
	fmt.Println(w, len(w), cap(w))
}
