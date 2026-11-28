// contributor: zenobiatranoss
package main

import "fmt"

// constraints decide which operations are legal inside a generic body.
// comparable allows == and !=; a union of basic types allows + and ordering;
// an approximate term ~T matches any defined type whose underlying type is T.

type Celsius float64

func Equal[T comparable](a, b T) bool {
	return a == b
}

func NotEqual[T comparable](a, b T) bool {
	return a != b
}

func Sum[T ~int | ~int64 | ~float64](xs []T) T {
	var total T
	for _, x := range xs {
		total += x
	}
	return total
}

func Convert[T ~int64 | ~float64](x int) T {
	return T(x)
}

func Pick[T int | string](cond bool, a, b T) T {
	if cond {
		return a
	}
	return b
}

func main() {
	fmt.Println(Equal(1, 1))
	fmt.Println(Equal("a", "b"))
	fmt.Println(NotEqual(2.5, 2.5))
	fmt.Println(Equal(3, 4))
	fmt.Println(Sum([]int{1, 2, 3}))
	fmt.Println(Sum([]Celsius{1.5, 2.5}))
	fmt.Println(Sum([]float64{0.5, 0.25}))
	fmt.Println(Convert[int64](9))
	fmt.Println(Convert[float64](9))
	fmt.Println(Pick(1 == 1, 10, 20))
	fmt.Println(Pick(false, "x", "y"))
}
