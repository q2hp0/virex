// contributor: zenobiatranoss
package main

import (
	"fmt"
	"hash/adler32"
	"hash/crc32"
	"hash/crc64"
	"hash/fnv"
)

func main() {
	fmt.Println(adler32.Checksum([]byte("hello")))
	fmt.Println(crc32.ChecksumIEEE([]byte("hello")))
	tab := crc64.MakeTable(crc64.ISO)
	fmt.Println(crc64.Checksum([]byte("hello"), tab))
	h32 := fnv.New32a()
	h32.Write([]byte("hi"))
	fmt.Println(h32.Sum32())
	h64 := fnv.New64a()
	h64.Write([]byte("hi"))
	fmt.Println(h64.Sum64())
}
