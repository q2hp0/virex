// contributor: zenobiatranoss
package main

import (
	"encoding/hex"
	"fmt"
	"hash"
	"hash/crc64"
)

func main() {
	ecma := crc64.MakeTable(crc64.ECMA)
	iso := crc64.MakeTable(crc64.ISO)

	fox := []byte("The quick brown fox jumps over the lazy dog")
	fmt.Printf("%016x\n", crc64.Checksum(fox, ecma))
	fmt.Printf("%016x\n", crc64.Checksum(fox, iso))
	fmt.Printf("%016x\n", crc64.Checksum([]byte(""), ecma))
	fmt.Printf("%016x\n", crc64.Checksum([]byte("a"), ecma))
	fmt.Println(crc64.Size)

	// streaming through the hash.Hash64 surface, including the integer sum
	// and the byte slice sum.
	h := crc64.New(ecma)
	h.Write([]byte("abc"))
	h.Write([]byte("def"))
	fmt.Printf("%016x %s %d %d\n", h.Sum64(), hex.EncodeToString(h.Sum(nil)), h.Size(), h.BlockSize())

	h.Reset()
	h.Write([]byte("xyz"))
	fmt.Printf("%016x\n", h.Sum64())

	// Update continues from a seed, which is how checksums are chained.
	fmt.Printf("%016x\n", crc64.Update(0, iso, []byte("abc")))
	fmt.Printf("%016x\n", crc64.Update(0x1234, ecma, []byte("abc")))

	// a hash.Hash64 is assignable to a hash.Hash.
	var plain hash.Hash = h
	fmt.Println(hex.EncodeToString(plain.Sum(nil)))
}
