// contributor: zenobiatranoss
package main

import (
	"encoding/hex"
	"fmt"
	"hash/fnv"
)

func main() {
	// the 32 and 64 bit variants expose an integer sum, the 128 bit ones
	// only the byte slice form.
	h32 := fnv.New32()
	h32.Write([]byte("hello world"))
	fmt.Printf("%08x\n", h32.Sum32())

	h32a := fnv.New32a()
	h32a.Write([]byte("hello world"))
	fmt.Printf("%08x\n", h32a.Sum32())

	h64 := fnv.New64()
	h64.Write([]byte("hello world"))
	fmt.Printf("%016x\n", h64.Sum64())

	h64a := fnv.New64a()
	h64a.Write([]byte("hello world"))
	fmt.Printf("%016x\n", h64a.Sum64())

	h128 := fnv.New128()
	h128.Write([]byte("hello world"))
	fmt.Println(hex.EncodeToString(h128.Sum(nil)))

	h128a := fnv.New128a()
	h128a.Write([]byte("hello world"))
	fmt.Println(hex.EncodeToString(h128a.Sum(nil)))

	fmt.Println(h32.Size(), h32.BlockSize())

	// a later write continues from the previous state, and Reset restores
	// the offset basis.
	h64.Write([]byte("!!"))
	fmt.Printf("%016x\n", h64.Sum64())
	h32.Reset()
	fmt.Printf("%08x\n", h32.Sum32())

	fmt.Println(hex.EncodeToString(fnv.New128().Sum(nil)))
}
