// contributor: zenobiatranoss
package main

import "fmt"

func report(label string, m map[string]int, dst []int) {
	fmt.Println(label, len(m), dst)
}

func main() {
	m := map[string]int{"a": 1, "b": 2}
	dst := make([]int, 2)
	src := []int{7, 8}
	defer report("after", m, dst)
	defer copy(dst, src)
	defer delete(m, "a")
	fmt.Println("body", len(m), dst)
}
