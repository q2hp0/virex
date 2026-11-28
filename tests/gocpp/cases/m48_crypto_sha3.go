// contributor: zenobiatranoss
package main

import (
	"crypto/sha3"
	"encoding/hex"
	"fmt"
)

func main() {
	h := sha3.New256()
	h.Write([]byte("a"))
	fmt.Println(hex.EncodeToString(h.Sum(nil)))
	sum := sha3.Sum256([]byte("a"))
	fmt.Println(hex.EncodeToString(sum[:]))

	h2 := sha3.New512()
	h2.Write([]byte("abc"))
	fmt.Println(hex.EncodeToString(h2.Sum(nil)))
	sum512 := sha3.Sum512([]byte("abc"))
	fmt.Println(hex.EncodeToString(sum512[:]))

	h3 := sha3.New224()
	h3.Write([]byte("hello"))
	fmt.Println(hex.EncodeToString(h3.Sum(nil)))
	sum224 := sha3.Sum224([]byte("hello"))
	fmt.Println(hex.EncodeToString(sum224[:]))

	h4 := sha3.New384()
	h4.Write([]byte("hello"))
	fmt.Println(hex.EncodeToString(h4.Sum(nil)))
	sum384 := sha3.Sum384([]byte("hello"))
	fmt.Println(hex.EncodeToString(sum384[:]))

	// streaming across writes and Sum with prefix
	h5 := sha3.New256()
	h5.Write([]byte("he"))
	h5.Write([]byte("llo"))
	prefix := []byte("tag:")
	fmt.Println(hex.EncodeToString(h5.Sum(prefix)))
	h5.Reset()
	h5.Write([]byte("world"))
	fmt.Println(hex.EncodeToString(h5.Sum(nil)))
	fmt.Println(h5.Size(), h5.BlockSize())
}
