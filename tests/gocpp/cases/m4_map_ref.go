// contributor: zenobiatranoss
package main

import "fmt"

func fill(m map[string]int) {
	m["a"] = 1
}

func main() {
	m := make(map[string]int)
	n := m
	n["b"] = 2
	fill(m)
	fmt.Println(len(m), m["a"], m["b"], len(n))

	lit := map[string]int{}
	fmt.Println(lit == nil, len(lit))

	var zero map[string]int
	fmt.Println(zero == nil, len(zero))
	delete(zero, "x")
	fmt.Println(len(zero))
}
