// contributor: zenobiatranoss
package main

import (
	"crypto/rc4"
	"encoding/hex"
	"fmt"
)

func main() {
	c, err := rc4.NewCipher([]byte("Key"))
	fmt.Println(err == nil)
	dst := make([]byte, 9)
	c.XORKeyStream(dst, []byte("Plaintext"))
	fmt.Println(hex.EncodeToString(dst))
	c2, _ := rc4.NewCipher([]byte("Key"))
	out := make([]byte, 9)
	c2.XORKeyStream(out, dst)
	fmt.Println(string(out))
	// continue stream
	more := make([]byte, 5)
	c.XORKeyStream(more, []byte("world"))
	more2 := make([]byte, 5)
	c2.XORKeyStream(more2, []byte("world"))
	fmt.Println(hex.EncodeToString(more) == hex.EncodeToString(more2))
	c2.Reset()
	out2 := make([]byte, 5)
	c2.XORKeyStream(out2, []byte("Plain"))
	fmt.Println(hex.EncodeToString(out2))
	_, err2 := rc4.NewCipher([]byte(""))
	fmt.Println(err2 != nil)
}
