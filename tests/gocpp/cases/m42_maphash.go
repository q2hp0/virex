// contributor: zenobiatranoss
package main

import (
	"fmt"
	"hash/maphash"
)

func main() {
	s := maphash.MakeSeed()
	fmt.Println(maphash.Bytes(s, []byte("hi")) == maphash.Bytes(s, []byte("hi")))
	fmt.Println(maphash.String(s, "hi") == maphash.String(s, "hi"))
	var h maphash.Hash
	h.SetSeed(s)
	h.Write([]byte("hi"))
	fmt.Println(h.Sum64() == maphash.Bytes(s, []byte("hi")))
	h.Reset()
	h.WriteByte('a')
	n, err := h.WriteString("b")
	fmt.Println(n, err == nil)
	sum := h.Sum(nil)
	fmt.Println(len(sum))
	fmt.Println(h.BlockSize(), h.Size())
	fmt.Println(h.Seed() == s)
	h2 := maphash.Hash{}
	h2.SetSeed(s)
	_, _ = h2.Write([]byte("ab"))
	fmt.Println(h.Sum64() == h2.Sum64())
	// append sum
	h3 := maphash.Hash{}
	h3.SetSeed(s)
	h3.Write([]byte("x"))
	s3 := h3.Sum([]byte{1, 2, 3})
	fmt.Println(len(s3), s3[0], s3[1], s3[2])
}
