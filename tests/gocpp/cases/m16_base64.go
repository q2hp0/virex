// contributor: zenobiatranoss
package main

import (
	"encoding/base64"
	"encoding/hex"
	"fmt"
)

func show(name string, enc *base64.Encoding, s string) {
	b, err := enc.DecodeString(s)
	fmt.Printf("%s %q -> %s err=%v\n", name, s, hex.EncodeToString(b), err)
}

func main() {
	payload := []byte("hello world")
	fmt.Println(base64.StdEncoding.EncodeToString(payload))
	fmt.Println(base64.URLEncoding.EncodeToString(payload))
	fmt.Println(base64.RawStdEncoding.EncodeToString(payload))
	fmt.Println(base64.RawURLEncoding.EncodeToString(payload))

	// valid input of every length class, then the malformed inputs go
	// reports byte positions for.
	show("std", base64.StdEncoding, "YWJjZA==")
	show("std", base64.StdEncoding, "YWJjZA")
	show("std", base64.StdEncoding, "YQ==")
	show("std", base64.StdEncoding, "YQ==x")
	show("std", base64.StdEncoding, "YQ==\n\n")
	show("std", base64.StdEncoding, "YWJj\nZA==")
	show("std", base64.StdEncoding, "!!!!")
	show("std", base64.StdEncoding, "YQ=")
	show("std", base64.StdEncoding, "YQ")
	show("std", base64.StdEncoding, "")
	show("url", base64.URLEncoding, "-w")
	show("url", base64.URLEncoding, "_w")
	show("url", base64.URLEncoding, "/w==")
	show("rawurl", base64.RawURLEncoding, "_w")
	show("rawurl", base64.RawURLEncoding, "-w")
	show("rawstd", base64.RawStdEncoding, "YQ==")
	show("rawstd", base64.RawStdEncoding, "YWJj")
	show("strict", base64.StdEncoding.Strict(), "YR==")
	show("strict", base64.StdEncoding.Strict(), "YQ==")

	fmt.Println(base64.StdEncoding.EncodedLen(5), base64.StdEncoding.DecodedLen(8))
	fmt.Println(base64.RawStdEncoding.EncodedLen(5), base64.RawStdEncoding.DecodedLen(8))

	dst := make([]byte, 8)
	n, err := base64.StdEncoding.Decode(dst, []byte("aGVsbG8="))
	fmt.Println("decode:", n, err, string(dst[:n]))
	n2, err2 := base64.StdEncoding.Decode(dst, []byte("bad!"))
	fmt.Println("decode bad:", n2, err2)

	enc := base64.NewEncoding("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz+/")
	fmt.Println(enc.EncodeToString([]byte("hi there")))
	fmt.Println(base64.StdEncoding.WithPadding('.').EncodeToString([]byte("hi")))
	fmt.Println(base64.StdPadding, base64.NoPadding)

	// encode into a caller supplied buffer, which is the shape the stream
	// wrappers use.
	buf := make([]byte, base64.StdEncoding.EncodedLen(len(payload)))
	base64.StdEncoding.Encode(buf, payload)
	fmt.Println(string(buf))

	// AppendEncode/AppendDecode
	dst2 := []byte("pre:")
	dst2 = base64.StdEncoding.AppendEncode(dst2, []byte("hello"))
	fmt.Println(string(dst2))
	out, err3 := base64.StdEncoding.AppendDecode([]byte("got:"), []byte("aGVsbG8="))
	fmt.Println(string(out), err3)
	out2, err4 := base64.StdEncoding.AppendDecode(nil, []byte("bad!"))
	fmt.Println(string(out2), err4 == nil)
}
