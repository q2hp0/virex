// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	m := map[string]int{"a": 1, "b": 2}
	fmt.Println(m, len(m))
	fmt.Println(m["a"], m["missing"])

	m["c"] = 3
	m["a"] += 10
	m["b"]++
	delete(m, "missing")
	fmt.Println(m, len(m))

	empty := make(map[int]string)
	empty[1] = "one"
	fmt.Println(empty, len(empty))

	nested := map[string]map[string]int{"x": map[string]int{"y": 7}}
	fmt.Println(nested["x"]["y"], nested["none"]["absent"])
}
