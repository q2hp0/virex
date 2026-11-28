// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/rand/v2"
)

func main() {
	fmt.Println("before")
	// s must be greater than 1 and v at least 1, so this Zipf is nil.
	z := rand.NewZipf(rand.New(rand.NewPCG(1, 2)), 1.0, 1.0, 10)
	fmt.Println(z)
	fmt.Println(z.Uint64())
	fmt.Println("after")
}
