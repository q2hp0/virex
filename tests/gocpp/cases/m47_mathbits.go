// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/bits"
)

func main() {
	fmt.Println(bits.Len(0), bits.Len(1), bits.Len(5))
	fmt.Println(bits.OnesCount(0), bits.OnesCount(5), bits.OnesCount8(0xff))
	fmt.Println(bits.LeadingZeros8(1), bits.TrailingZeros8(8))
	fmt.Println(bits.RotateLeft32(1, 2), bits.RotateLeft32(1, -1))
	fmt.Println(bits.ReverseBytes16(0x0102))
}
