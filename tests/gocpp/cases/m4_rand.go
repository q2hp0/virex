// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/rand"
)

func main() {
	rand.Seed(1)
	n := rand.Intn(10)
	fmt.Println(n >= 0 && n < 10)

	m := rand.Int()
	fmt.Println(m >= 0)

	f := rand.Float64()
	fmt.Println(f >= 0 && f < 1)
}
