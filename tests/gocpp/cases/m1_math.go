// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math"
)

func main() {
	fmt.Println(math.Sqrt(2))
	fmt.Println(math.Abs(-3.5), math.Floor(2.9), math.Ceil(2.1))
	fmt.Println(math.Pow(2, 10), math.Trunc(-2.7))
	fmt.Printf("%.4f %.4f\n", math.Pi, math.E)
	fmt.Printf("%.6f\n", math.Sqrt(2))
}
