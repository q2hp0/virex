// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/rand/v2"
)

func main() {
	fmt.Println("before")
	r := rand.New(nil)
	fmt.Println("made")
	fmt.Println(r.Int64())
	fmt.Println("after")
}
