// contributor: zenobiatranoss
package main

import (
	"fmt"
	"maps"
)

func main() {
	m := map[string]int{"a": 1, "b": 2}
	n := maps.Clone(m)
	n["a"] = 9
	fmt.Println(m["a"], n["a"], len(m), len(n))

	dst := map[string]int{"b": 5, "c": 3}
	maps.Copy(dst, m)
	fmt.Println(dst["a"], dst["b"], dst["c"], len(dst))

	fmt.Println(maps.Equal(map[int]int{1: 2, 3: 4}, map[int]int{3: 4, 1: 2}))
	fmt.Println(maps.Equal(map[int]int{1: 2}, map[int]int{1: 3}))
	fmt.Println(maps.Equal(map[int]int(nil), map[int]int{}))

	eq := maps.EqualFunc(map[string]int{"a": 1, "b": -2}, map[string]int{"b": 2, "a": -1}, func(a, b int) bool {
		if a < 0 {
			a = -a
		}
		if b < 0 {
			b = -b
		}
		return a == b
	})
	fmt.Println(eq)

	d := map[int]int{1: 10, 2: 20, 3: 30, 4: 40}
	maps.DeleteFunc(d, func(k, v int) bool {
		return k%2 == 0 || v > 30
	})
	fmt.Println(len(d), d[1], d[2], d[3], d[4])
}
