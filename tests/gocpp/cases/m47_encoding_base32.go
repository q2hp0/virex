// contributor: zenobiatranoss
package main

import (
	"encoding/base32"
	"fmt"
)

func main() {
	s := base32.StdEncoding.EncodeToString([]byte("foobar"))
	fmt.Println(s)
	b, err := base32.StdEncoding.DecodeString(s)
	fmt.Println(string(b), err == nil)
	h := base32.HexEncoding.EncodeToString([]byte("foobar"))
	fmt.Println(h)
	b2, err2 := base32.HexEncoding.DecodeString(h)
	fmt.Println(string(b2), err2 == nil)
}
