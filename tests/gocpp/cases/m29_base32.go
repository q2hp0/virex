// contributor: zenobiatranoss
package main

import (
	"encoding/ascii85"
	"encoding/base32"
	"fmt"
)

func main() {
	// RFC 4648 section 10 test vectors, plus a few longer inputs.
	inputs := []string{"", "f", "fo", "foo", "foob", "fooba", "foobar",
		"0123456789", "abcdefghijklmnopqrstuvwxyz"}
	for _, s := range inputs {
		std := base32.StdEncoding.EncodeToString([]byte(s))
		hex := base32.HexEncoding.EncodeToString([]byte(s))
		raw := base32.StdEncoding.WithPadding(base32.NoPadding).
			EncodeToString([]byte(s))
		fmt.Printf("%q std=%q hex=%q raw=%q %d %d\n", s, std, hex, raw,
			base32.StdEncoding.EncodedLen(len(s)),
			base32.StdEncoding.DecodedLen(len(s)))
	}

	// A custom alphabet and a non-default padding character.
	custom := base32.NewEncoding("abcdefghijklmnopqrstuvwxyz234567")
	fmt.Println(custom.EncodeToString([]byte("Hello, World!")))
	fmt.Println(base32.StdEncoding.WithPadding('-').EncodeToString([]byte("foobar")))
	fmt.Println(base32.StdEncoding.WithPadding(base32.NoPadding).
		EncodeToString([]byte("foobar")))

	// Decoding, including the exact byte position of every corruption.
	cases := []string{
		"MY======", "MZXQ====", "MZXW6===", "MZXW6YQ=", "MZXW6YTB",
		"MZXW6YTBOI======", "MY", "MY=", "MY=====", "MY=======", "MY======A",
		"M", "MZ", "MZX", "MZXW", "MZXW6", "MZXW6Y", "MZXW6YT", "MZXW6YTBOI",
		"mzxw6ytboi======", "MZ\r\nXW6YTB", "M=Y=====", "========", "A=======",
		"AA======", "AAA=====", "AAAA====", "AAAAA===", "AAAAAA==",
		"AAAAAAA=", "AAAAAAAA", "!!!!====",
	}
	for _, s := range cases {
		b, err := base32.StdEncoding.DecodeString(s)
		fmt.Printf("std %q -> %q %v\n", s, string(b), err)
	}
	raw := base32.StdEncoding.WithPadding(base32.NoPadding)
	for _, s := range cases {
		b, err := raw.DecodeString(s)
		fmt.Printf("raw %q -> %q %v\n", s, string(b), err)
	}

	// Decode writes into a caller slice and reports the byte count.
	src := []byte("MZXW6YTBOI======")
	dst := make([]byte, base32.StdEncoding.DecodedLen(len(src)))
	n, err := base32.StdEncoding.Decode(dst, src)
	fmt.Println("decode", n, err, string(dst[:n]))
	// Newlines are ignored by DecodeString and by Decode.
	n, err = base32.StdEncoding.Decode(dst, []byte("MZ\r\nXW6YTB"))
	fmt.Println("decode-nl", n, err, string(dst[:n]))

	// Append helpers extend the destination.
	fmt.Printf("%q\n", base32.StdEncoding.AppendEncode([]byte("x:"), []byte("hi")))
	fmt.Printf("%q\n", base32.StdEncoding.AppendEncode([]byte(""), []byte("")))
	out, err := base32.StdEncoding.AppendDecode([]byte("x:"), []byte("NBUQ===="))
	fmt.Printf("%q %v\n", string(out), err)

	// ascii85 one-shot encoding, including the z shortcut for four zero
	// bytes and the truncated final block.
	raw85 := []string{"", "a", "ab", "abc", "abcd", "abcde", "abcdef",
		string([]byte{0, 0, 0, 0}), "hello, world",
		"The quick brown fox jumps over the lazy dog."}
	for _, s := range raw85 {
		dst := make([]byte, ascii85.MaxEncodedLen(len(s)))
		n := ascii85.Encode(dst, []byte(s))
		fmt.Printf("enc %q -> %q %d\n", s, string(dst[:n]), n)
	}

	// ascii85 decoding with and without flush, plus whitespace and errors.
	dec := []string{"", "a", "ab", "abc", "abcd", "abcde", "z", "zz",
		"!!!!!", "!!!!", "!!!", "!!", "!", "uuuuu", "vvvvv", "!!!!!z",
		"!!!!! z", "!!!!!\n", "~>", "<~", "!!!!!~>", "!!!!!x", "!!!!!!",
		"zzzzz", "!!!!! !!!!!"}
	for _, s := range dec {
		dst := make([]byte, 100)
		n, k, err := ascii85.Decode(dst, []byte(s), true)
		fmt.Printf("flush %q -> %q %d %d %v\n", s, string(dst[:n]), n, k, err)
	}
	for _, s := range dec {
		dst := make([]byte, 100)
		n, k, err := ascii85.Decode(dst, []byte(s), false)
		fmt.Printf("nof %q -> %q %d %d %v\n", s, string(dst[:n]), n, k, err)
	}
	short := make([]byte, 3)
	n, k, err := ascii85.Decode(short, []byte("!!!!!z"), true)
	fmt.Printf("short -> %q %d %d %v\n", string(short[:n]), n, k, err)

	// base32 AppendEncode/AppendDecode
	b32dst := []byte("pre:")
	b32dst = base32.StdEncoding.AppendEncode(b32dst, []byte("hello"))
	fmt.Println(string(b32dst))
	b32out, b32err := base32.StdEncoding.AppendDecode([]byte("got:"), []byte("NBSWY3DP"))
	fmt.Println(string(b32out), b32err)
}
