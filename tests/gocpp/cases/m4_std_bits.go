// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/bits"
)

func main() {
	fmt.Println(bits.OnesCount64(255))
	fmt.Println(bits.Len64(255))
	fmt.Println(bits.TrailingZeros64(16))
	fmt.Println(bits.TrailingZeros64(0))
	fmt.Println(bits.LeadingZeros64(1))
}
