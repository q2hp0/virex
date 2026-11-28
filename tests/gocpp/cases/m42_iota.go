// contributor: zenobiatranoss
package main

import "fmt"

const (
	A = iota
	B
	C = 10
	D
	E = iota
)

const (
	_  = iota
	KB = 1 << (10 * iota)
	MB
	GB
)

const (
	a, b = iota, iota + 10
	c, d
)

const single = iota

const (
	x float64 = iota + 0.5
	y
	z = 9.5
	w
)

func main() {
	fmt.Println(A, B, C, D, E)
	fmt.Println(KB, MB, GB)
	fmt.Println(a, b, c, d)
	fmt.Println(single)
	fmt.Println(x, y, z, w)

	const (
		P = iota * 3
		Q
		R
	)
	fmt.Println(P, Q, R)
}
