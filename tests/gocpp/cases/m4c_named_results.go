// contributor: zenobiatranoss
package main

import "fmt"

func pair() (a int, b string) {
	a = 1
	b = "x"
	return
}

func early(n int) (out int) {
	if n > 0 {
		return n * 2
	}
	out = -1
	return
}

func blank() (_ int) {
	return
}

func two() (int, error) {
	return 7, nil
}

func main() {
	a, b := pair()
	fmt.Println(a, b)
	fmt.Println(early(3), early(0))
	fmt.Println(blank())
	x, err := two()
	fmt.Println(x, err)
}
