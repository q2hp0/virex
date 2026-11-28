// contributor: zenobiatranoss
package main

import (
	"cmp"
	"fmt"
	"slices"
)

type item struct {
	name string
	n    int
}

func main() {
	nums := []int{5, 2, 8, 1, 9, 3}
	slices.Sort(nums)
	fmt.Println("sorted:", nums)
	fmt.Println("issorted:", slices.IsSorted(nums))
	fmt.Println("contains:", slices.Contains(nums, 8), slices.Contains(nums, 42))
	fmt.Println("index:", slices.Index(nums, 9), slices.Index(nums, 42))

	i, ok := slices.BinarySearch(nums, 8)
	fmt.Println("bs8:", i, ok)
	i, ok = slices.BinarySearch(nums, 4)
	fmt.Println("bs4:", i, ok)

	fmt.Println("maxmin:", slices.Max(nums), slices.Min(nums))
	fmt.Println("cmp:", slices.Compare([]int{1, 2}, []int{1, 3}),
		slices.Compare([]int{1, 2, 3}, []int{1, 2}),
		slices.Compare([]int{1, 2}, []int{1, 2}))
	fmt.Println("equal:", slices.Equal(nums, nums),
		slices.Equal([]int{1}, []int{1, 2}))

	r := slices.Clone(nums)
	slices.Reverse(r)
	fmt.Println("reverse:", r)

	fmt.Println("compact:", slices.Compact([]int{1, 1, 2, 2, 2, 3, 1}))
	fmt.Println("delete:", slices.Delete(nums, 1, 3))
	fmt.Println("deletefunc:", slices.DeleteFunc(slices.Clone(nums),
		func(v int) bool { return v%2 == 0 }))
	fmt.Println("insert:", slices.Insert(nums, 2, 100, 200))
	fmt.Println("insert0:", slices.Insert(nums, 0, 7))
	fmt.Println("insertend:", slices.Insert(nums, len(nums), 7))
	fmt.Println("replace:", slices.Replace(nums, 1, 4, 7))
	fmt.Println("replacemore:", slices.Replace(nums, 1, 3, 7, 8, 9))
	fmt.Println("replacenone:", slices.Replace(nums, 2, 2, 4))
	fmt.Println("grow:", slices.Grow(nums, 10), len(slices.Grow(nums, 10)))
	fmt.Println("clip:", slices.Clip(nums))
	fmt.Println("repeat:", slices.Repeat([]string{"a", "b"}, 2))
	fmt.Println("concat:", slices.Concat([]int{1, 2}, []int{3}, []int{4, 5}))

	// functional variants.
	items := []item{{"b", 2}, {"a", 3}, {"c", 1}, {"d", 2}}
	slices.SortFunc(items, func(a, b item) int { return cmp.Compare(a.n, b.n) })
	fmt.Println("sortfunc:", items)
	slices.SortStableFunc(items, func(a, b item) int { return cmp.Compare(a.n, b.n) })
	fmt.Println("stable:", items)

	words := []string{"pear", "apple", "fig"}
	slices.SortFunc(words, func(a, b string) int { return cmp.Compare(b, a) })
	fmt.Println("desc:", words)
	fmt.Println("sortedfunc:", slices.IsSortedFunc(words,
		func(a, b string) int { return cmp.Compare(b, a) }))

	ci, cok := slices.BinarySearchFunc(nums, 8, func(a, b int) int {
		return cmp.Compare(a, b)
	})
	fmt.Println("bsfunc:", ci, cok)

	fmt.Println("indexfunc:", slices.IndexFunc(nums, func(v int) bool {
		return v > 7
	}))
	fmt.Println("containsfunc:", slices.ContainsFunc(nums, func(v int) bool {
		return v < 0
	}))
	fmt.Println("equalfunc:", slices.EqualFunc([]int{1, 2}, []int{2, 4},
		func(a, b int) bool { return a*2 == b }))
	fmt.Println("comparefunc:", slices.CompareFunc([]int{1, 2}, []int{1, 3},
		func(a, b int) int { return cmp.Compare(a, b) }))
	fmt.Println("compactfunc:", slices.CompactFunc([]string{"a", "A", "b", "B", "b"},
		func(a, b string) bool { return a[0]|32 == b[0]|32 }))

	maxi := slices.MaxFunc(items, func(a, b item) int { return cmp.Compare(a.n, b.n) })
	mini := slices.MinFunc(items, func(a, b item) int { return cmp.Compare(a.n, b.n) })
	fmt.Println("maxminfunc:", maxi, mini)
	fmt.Println("cmpapi:", cmp.Compare(3, 5), cmp.Compare("b", "a"), cmp.Less(1, 2))
}
