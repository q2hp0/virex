// contributor: zenobiatranoss
package main

import (
	"fmt"
	"slices"
)

func main() {
	a := []int{1, 2, 3}
	b := slices.Clone(a)
	b[0] = 9
	fmt.Println(len(a), a[0], a[1], a[2], b[0])

	c := slices.Clip([]int{1, 2, 3, 4, 5}[:2])
	fmt.Println(len(c), cap(c), c[0], c[1])

	fmt.Println(slices.Repeat([]string{"ab"}, 3))

	d := slices.Concat([]int{1}, []int{2, 3}, []int{}, []int{4})
	fmt.Println(d)

	e := []int{1, 2, 3, 4}
	f := slices.Delete(e, 1, 3)
	fmt.Println(e, f)

	g := slices.DeleteFunc([]int{1, 2, 3, 4, 5}, func(v int) bool { return v%2 == 0 })
	fmt.Println(g)

	h := slices.Insert([]int{1, 4}, 1, 2, 3)
	fmt.Println(h)

	i := slices.Replace([]int{1, 2, 3, 4}, 1, 3, 8, 9, 10)
	fmt.Println(i)

	j := slices.Grow([]int{1, 2}, 4)
	fmt.Println(len(j), cap(j) >= 6, j[0], j[1])

	fmt.Println(slices.Compact([]int{1, 1, 2, 2, 2, 3, 1}))
	fmt.Println(slices.CompactFunc([]int{1, 1, 3, 5, 4, 4}, func(a, b int) bool {
		return a%2 == b%2
	}))

	fmt.Println(slices.Max([]int{3, 1, 4}), slices.Min([]int{3, 1, 4}))
	fmt.Println(slices.MaxFunc([]string{"a", "bbbb", "cc"}, func(a, b string) int {
		if len(a) < len(b) {
			return -1
		}
		if len(a) > len(b) {
			return 1
		}
		return 0
	}))

	r := []int{3, 1, 2}
	slices.Reverse(r)
	fmt.Println(r)
}
