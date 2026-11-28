// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sort"
	"strings"
)

type Person struct {
	Name string
	Age  int
}

func main() {
	nums := []int{5, 2, 9, 1, 7}
	sort.Slice(nums, func(i, j int) bool { return nums[i] < nums[j] })
	fmt.Println(nums)
	fmt.Println(sort.SliceIsSorted(nums, func(i, j int) bool { return nums[i] < nums[j] }))

	people := []Person{{"b", 30}, {"a", 20}, {"c", 25}}
	sort.SliceStable(people, func(i, j int) bool { return people[i].Name < people[j].Name })
	fmt.Println(people)

	words := []string{"pear", "apple", "fig"}
	sort.Slice(words, func(i, j int) bool { return len(words[i]) < len(words[j]) })
	fmt.Println(words)

	fmt.Println(strings.Map(func(r rune) rune {
		if r >= 'a' && r <= 'z' {
			return r - 32
		}
		return r
	}, "hello, world"))

	fmt.Println(strings.IndexFunc("abc123", func(r rune) bool { return r >= '0' && r <= '9' }))
	fmt.Println(strings.IndexFunc("abc", func(r rune) bool { return r == 'z' }))
	fmt.Println(strings.FieldsFunc("a,b;c  d", func(r rune) bool {
		return r == ',' || r == ';' || r == ' '
	}))

	fmt.Println(strings.Map(func(r rune) rune {
		if r == ' ' {
			return -1
		}
		return r
	}, "a b c"))

	idx := sort.Search(10, func(i int) bool { return i*i >= 30 })
	fmt.Println(idx)
}
