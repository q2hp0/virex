// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	var fs []func() int
	for i := 0; i < 6; i++ {
		if i == 2 {
			continue
		}
		if i == 5 {
			break
		}
		fs = append(fs, func() int { return i * 10 })
	}
	for _, f := range fs {
		fmt.Println(f())
	}

	var gs []func() (int, int)
	for i, j := 0, 10; i < 3; i, j = i+1, j-1 {
		gs = append(gs, func() (int, int) { return i, j })
	}
	for _, g := range gs {
		a, b := g()
		fmt.Println(a, b)
	}

	total := 0
	for i := 0; i < 4; i++ {
		f := func() { total += i }
		f()
	}
	fmt.Println(total)
}
