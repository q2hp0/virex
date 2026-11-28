// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	counts := map[string]int{"a": 1, "b": 2}

	v, ok := counts["a"]
	fmt.Println(v, ok)

	v, ok = counts["missing"]
	fmt.Println(v, ok)

	_, present := counts["b"]
	fmt.Println(present)

	var zero int
	var found bool
	zero, found = counts["nope"]
	fmt.Println(zero, found)

	total := 0
	for _, c := range counts {
		total += c
	}
	fmt.Println(total)

	if n, hit := counts["b"]; hit {
		fmt.Println("hit", n)
	} else {
		fmt.Println("miss")
	}

	names := map[string]string{}
	name, has := names["x"]
	fmt.Println(name == "", has)
}
