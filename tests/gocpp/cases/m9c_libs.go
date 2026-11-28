// contributor: zenobiatranoss
package main

import (
	"crypto/sha256"
	"encoding/base64"
	"encoding/hex"
	"fmt"
	"hash/crc32"
	"strings"
	"unicode"
)

func main() {
	data := []byte("hello")
	sum := sha256.Sum256(data)
	fmt.Println(hex.EncodeToString(sum[:]))
	fmt.Printf("%x\n", sum)
	fmt.Println(crc32.ChecksumIEEE(data))

	enc := hex.EncodeToString([]byte{0, 1, 255, 16})
	fmt.Println(enc)
	dec, err := hex.DecodeString(enc)
	fmt.Println(dec, err)
	_, err = hex.DecodeString("zz")
	fmt.Println(err)
	_, err = hex.DecodeString("abc")
	fmt.Println(err)
	fmt.Println(hex.EncodedLen(3), hex.DecodedLen(6))

	b64 := base64.StdEncoding.EncodeToString([]byte("hello, world"))
	fmt.Println(b64)
	back, err := base64.StdEncoding.DecodeString(b64)
	fmt.Println(string(back), err)
	_, err = base64.StdEncoding.DecodeString("a$b")
	fmt.Println(err)
	fmt.Println(base64.URLEncoding.EncodeToString([]byte{0xfb, 0xff}))
	fmt.Println(base64.RawStdEncoding.EncodeToString([]byte("abc")))
	fmt.Println(base64.StdEncoding.EncodedLen(5), base64.StdEncoding.DecodedLen(8))

	fmt.Println(strings.EqualFold("Go", "gO"))
	fmt.Println(strings.ToTitle("hello world"))
	before, after, found := strings.Cut("a=b=c", "=")
	fmt.Println(before, after, found)
	p, ok := strings.CutPrefix("foobar", "foo")
	fmt.Println(p, ok)
	s, ok2 := strings.CutSuffix("foobar", "bar")
	fmt.Println(s, ok2)

	fmt.Println(unicode.IsLetter('A'), unicode.IsDigit('7'), unicode.IsSpace('\t'))
	fmt.Println(unicode.ToUpper('q'), string(unicode.ToUpper('q')))
	fmt.Println(unicode.IsUpper('A'), unicode.IsLower('a'), unicode.IsPunct('!'))
}
