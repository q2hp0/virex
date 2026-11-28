// contributor: zenobiatranoss
package main

import (
	"fmt"
	. "math"
)

func apply(f func(float64) float64, x float64) float64 {
	return f(x)
}

func main() {
	s := Sin
	fmt.Println(s(0))
	fmt.Println(apply(Cos, 0))
	fmt.Println(apply(Sqrt, 16))
	fmt.Println(Pow(2, 8))
	fmt.Println(Max(3, 7))
	fmt.Println(IsNaN(NaN()))
	fmt.Println(Floor(3.9))
}
