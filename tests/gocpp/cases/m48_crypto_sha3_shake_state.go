// contributor: zenobiatranoss
package main

import (
	"crypto/sha3"
	"encoding/hex"
	"fmt"
)

func main() {
	s := sha3.NewSHAKE128()
	s.Write([]byte("data"))
	out := make([]byte, 8)
	n, err := s.Read(out)
	fmt.Println(n, err == nil, hex.EncodeToString(out))
	out2 := make([]byte, 8)
	n, err = s.Read(out2)
	fmt.Println(n, err == nil, hex.EncodeToString(out2))
	fmt.Println(hex.EncodeToString(sha3.SumSHAKE128([]byte("data"), 16)))

	s2 := sha3.NewSHAKE256()
	s2.Write([]byte("a"))
	s2.Write([]byte("b"))
	o := make([]byte, 20)
	s2.Read(o)
	fmt.Println(hex.EncodeToString(o))
	s2.Reset()
	s2.Write([]byte("ab"))
	o2 := make([]byte, 20)
	s2.Read(o2)
	fmt.Println(hex.EncodeToString(o2))
	fmt.Println(s2.BlockSize())
	fmt.Println(s.BlockSize())

	s3 := sha3.NewSHAKE128()
	s3.Write([]byte("hello"))
	r := make([]byte, 100)
	s3.Read(r)
	fmt.Println(hex.EncodeToString(r))
}
