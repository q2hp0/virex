// contributor: zenobiatranoss
package main

import (
	"crypto/sha1"
	"crypto/sha512"
	"encoding/hex"
	"fmt"
	"hash"
	"hash/adler32"
)

func main() {
	msg := []byte("hello world")

	// sha1 one-shot and streaming must agree.
	s1 := sha1.Sum(msg)
	fmt.Printf("sha1=%x\n", s1[:])
	h1 := sha1.New()
	h1.Write([]byte("hello "))
	h1.Write([]byte("world"))
	fmt.Printf("sha1stream=%x size=%d bs=%d\n", h1.Sum(nil), h1.Size(),
		h1.BlockSize())
	fmt.Println(sha1.Size, sha1.BlockSize)

	// the sha512 family, one-shot.
	a := sha512.Sum512(msg)
	fmt.Printf("sha512=%x\n", a[:])
	b := sha512.Sum384(msg)
	fmt.Printf("sha384=%x\n", b[:])
	c := sha512.Sum512_224(msg)
	fmt.Printf("sha512_224=%x\n", c[:])
	d := sha512.Sum512_256(msg)
	fmt.Printf("sha512_256=%x\n", d[:])

	// and through the streaming interface.
	h5 := sha512.New()
	h5.Write(msg)
	fmt.Printf("sha512stream=%x size=%d bs=%d\n", h5.Sum(nil), h5.Size(),
		h5.BlockSize())

	h3 := sha512.New384()
	h3.Write(msg)
	fmt.Printf("sha384stream=%x\n", h3.Sum(nil))

	h224 := sha512.New512_224()
	h224.Write(msg)
	fmt.Printf("sha512_224stream=%x\n", h224.Sum(nil))

	h256 := sha512.New512_256()
	h256.Write(msg)
	fmt.Printf("sha512_256stream=%x\n", h256.Sum(nil))

	fmt.Println(sha512.Size, sha512.Size224, sha512.Size256, sha512.Size384,
		sha512.BlockSize)

	// a sha512 hash is a plain hash.Hash.
	var plain hash.Hash = sha512.New()
	plain.Write([]byte("abc"))
	fmt.Printf("plainsha512=%x\n", plain.Sum(nil))

	// adler32, both the integer checksum and the streaming form.
	fmt.Printf("adler=%08x\n", adler32.Checksum(msg))
	az := adler32.New()
	az.Write(msg)
	fmt.Printf("adlerstream=%08x size=%d bs=%d\n", az.Sum32(), az.Size(),
		az.BlockSize())
	az.Reset()
	az.Write([]byte("abc"))
	fmt.Printf("adlerreset=%08x\n", az.Sum32())
	fmt.Printf("adlerempty=%x\n", adler32.New().Sum(nil))
	fmt.Println(adler32.Size)

	// a 300 byte message crosses several sha512 blocks and exercises the
	// length encoding beyond a single 64 bit word.
	big := make([]byte, 300)
	for i := range big {
		big[i] = byte(i)
	}
	bs := sha512.Sum512(big)
	fmt.Printf("bigsha512=%x\n", bs[:])
	b1 := sha1.Sum(big)
	fmt.Printf("bigsha1=%x\n", b1[:])
	fmt.Printf("bigadler=%08x\n", adler32.Checksum(big))

	fmt.Println(hex.EncodeToString(sha1.New().Sum(nil)))
}
