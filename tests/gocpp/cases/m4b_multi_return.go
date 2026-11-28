// contributor: zenobiatranoss
package main

import "fmt"

type pair struct {
	A int
	B string
}

func split(n int) (int, int) {
	return n / 10, n % 10
}

func label(n int) (string, bool) {
	if n < 0 {
		return "negative", false
	}
	return "non-negative", true
}

func combine() (int, string) {
	hi, lo := split(42)
	name, ok := label(hi)
	if !ok {
		return 0, "?"
	}
	return hi*100 + lo, fmt.Sprintf("%s:%d", name, lo)
}

func first(a, b int) int {
	x, _ := split(a + b)
	return x
}

func passthrough() (int, int) {
	return split(99)
}

func main() {
	a, b := split(37)
	fmt.Println(a, b)

	sum, text := combine()
	fmt.Println(sum, text)

	x, y := passthrough()
	fmt.Println(x, y)

	fmt.Println(first(3, 4))

	var p pair
	p.A, p.B = combine()
	fmt.Println(p.A, p.B)

	n, ok := label(-5)
	fmt.Println(n, ok)

	_, only := split(58)
	fmt.Println(only)
}
