// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sort"
)

func main() {
	a := []int{5, 1, 4, 2, 3}
	sort.Ints(a)
	fmt.Println(a)

	names := []string{"pear", "apple", "banana"}
	sort.Strings(names)
	fmt.Println(names)

	f := []float64{2.5, 1.5, 3.5}
	sort.Float64s(f)
	fmt.Println(f)

	fmt.Println(sort.SearchInts(a, 3), sort.SearchInts(a, 9))
	fmt.Println(sort.SearchInts([]int{}, 1))
}
