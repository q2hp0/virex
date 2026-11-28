// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/rand/v2"
)

func main() {
	fmt.Println("before")
	r := rand.New(rand.NewPCG(1, 2))
	fmt.Println(r.Int64N(0))
	fmt.Println("after")
}
