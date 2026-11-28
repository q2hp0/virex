// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/rand/v2"
)

type id int

func main() {
	// package-level values are seeded differently in go and virex, so only
	// the documented range and zero cases are compared here.
	fmt.Println(rand.N(1) == 0)
	fmt.Println(rand.N(int8(8)) >= 0 && rand.N(int8(8)) < 8)
	fmt.Println(rand.N(int16(16)) >= 0 && rand.N(int16(16)) < 16)
	fmt.Println(rand.N(int32(32)) >= 0 && rand.N(int32(32)) < 32)
	fmt.Println(rand.N(int64(64)) >= 0 && rand.N(int64(64)) < 64)

	var u uint = rand.N(uint(128))
	fmt.Println(u < 128)
	var u8 byte = rand.N(byte(16))
	fmt.Println(u8 < 16)
	var u16 uint16 = rand.N(uint16(32))
	fmt.Println(u16 < 32)
	var u32 uint32 = rand.N(uint32(64))
	fmt.Println(u32 < 64)
	var u64 uint64 = rand.N(uint64(128))
	fmt.Println(u64 < 128)
	var up uintptr = rand.N(uintptr(256))
	fmt.Println(up < 256)

	var r rune = rand.N('z')
	fmt.Println(r >= 0 && r < 'z')
	var d id = rand.N(id(32))
	fmt.Println(d >= 0 && d < id(32))

	for i := 0; i < 4; i++ {
		x := rand.N(1000)
		fmt.Println(x >= 0 && x < 1000)
	}
}
