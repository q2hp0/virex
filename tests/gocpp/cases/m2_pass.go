// contributor: zenobiatranoss
package main

import "fmt"

func sum(a [3]int) int {
	a[0] = 99
	return a[0] + a[1] + a[2]
}

func bump(s []int) {
	s[0]++
}

func main() {
	a := [3]int{1, 2, 3}
	fmt.Println(sum(a), a)

	s := []int{1, 2}
	bump(s)
	fmt.Println(s)

	i := 0
	v := 0
	for i, v = range s {
		fmt.Println(i, v)
	}
	fmt.Println(i, v)
}
