// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	var m map[string]int
	fmt.Println(len(m), m["missing"])
	m["x"] = 1
	fmt.Println("unreachable")
}
