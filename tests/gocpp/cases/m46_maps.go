// contributor: zenobiatranoss
package main

import (
	"fmt"
	"maps"
)

func main() {
	m := map[string]int{"a": 1, "b": 2}
	c := maps.Clone(m)
	fmt.Println(len(c), c["a"], c["b"])
	fmt.Println(maps.Equal(m, c))
	c["a"] = 9
	fmt.Println(maps.Equal(m, c), m["a"], c["a"])
	e1 := map[string]int{}
	e2 := map[string]int{}
	fmt.Println(maps.Equal(e1, e2))
}
