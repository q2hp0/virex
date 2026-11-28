// contributor: zenobiatranoss
package main

import (
	"fmt"
	"slices"
)

func main() {
	s := []int{3, 1, 2, 2}
	slices.Sort(s)
	fmt.Println(s)
	fmt.Println(slices.IsSorted(s), slices.IsSorted([]int{2, 1}))
	fmt.Println(slices.Contains(s, 2), slices.Contains(s, 9))
	fmt.Println(slices.Index(s, 2), slices.Index(s, 9))
	c := slices.Clone(s)
	fmt.Println(slices.Equal(s, c), slices.Equal(s, []int{1, 2}))
	r := []int{1, 2, 3}
	slices.Reverse(r)
	fmt.Println(r)
}
