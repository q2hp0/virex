// contributor: zenobiatranoss
package main

import (
	"crypto/md5"
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"hash"
	"hash/crc32"
)

func main() {
	fmt.Printf("md5=%x\n", md5.Sum([]byte("hello")))
	fmt.Printf("sha256=%x\n", sha256.Sum256([]byte("hello")))
	fmt.Printf("sha224=%x\n", sha256.Sum224([]byte("hello")))

	var h hash.Hash = md5.New()
	h.Write([]byte("abc"))
	h.Write([]byte("def"))
	fmt.Printf("md5stream=%x size=%d bs=%d\n", h.Sum(nil), h.Size(), h.BlockSize())
	h.Reset()
	h.Write([]byte("xyz"))
	fmt.Printf("md5reset=%x\n", h.Sum(nil))

	s := sha256.New()
	s.Write([]byte("hello world"))
	fmt.Printf("sha256stream=%x\n", s.Sum(nil))

	s224 := sha256.New224()
	s224.Write([]byte("hello world"))
	fmt.Printf("sha224stream=%x\n", s224.Sum(nil))

	c := crc32.NewIEEE()
	c.Write([]byte("The quick brown fox jumps over the lazy dog"))
	fmt.Printf("crcstream=%x size=%d bs=%d\n", c.Sum(nil), c.Size(), c.BlockSize())

	fmt.Printf("crcabc=%08x\n", crc32.Checksum([]byte("abc"), crc32.IEEETable))
	fmt.Printf("crccast=%08x\n", crc32.Checksum([]byte("abc"), crc32.MakeTable(crc32.Castagnoli)))
	fmt.Printf("crckoop=%08x\n", crc32.Checksum([]byte("abc"), crc32.MakeTable(crc32.Koopman)))
	fmt.Printf("crcupd=%08x\n", crc32.Update(0, crc32.IEEETable, []byte("abc")))

	ct := crc32.New(crc32.MakeTable(crc32.Castagnoli))
	ct.Write([]byte("abc"))
	fmt.Printf("crcnew=%x\n", ct.Sum(nil))

	fmt.Println(crc32.Size, md5.Size, md5.BlockSize, sha256.Size, sha256.Size224, sha256.BlockSize)
	fmt.Println(hex.EncodeToString(md5.New().Sum([]byte("pre"))))

	prefix := []byte("tag:")
	sp := sha256.New()
	sp.Write([]byte("body"))
	fmt.Printf("prefixsum=%x\n", sp.Sum(prefix))
}
