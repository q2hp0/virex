// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	var fs []func() int
	for _, v := range []int{1, 2, 3} {
		fs = append(fs, func() int { return v * v })
	}
	for _, f := range fs {
		fmt.Println(f())
	}

	var gs []func() string
	names := []string{"a", "b", "c"}
	for i, name := range names {
		gs = append(gs, func() string {
			return fmt.Sprint(i) + name
		})
	}
	for _, g := range gs {
		fmt.Println(g())
	}
}
