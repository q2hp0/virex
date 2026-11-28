// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/rand/v2"
)

func main() {
	r := rand.New(rand.NewPCG(1, 2))
	fmt.Println(r.IntN(10))
	fmt.Println(r.Uint64())
	fmt.Println(r.Float64() >= 0.0)
}
