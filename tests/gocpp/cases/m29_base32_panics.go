// contributor: zenobiatranoss
package main

import (
	"encoding/base32"
	"fmt"
)

func try(name string, f func()) {
	defer func() {
		if r := recover(); r != nil {
			fmt.Println(name, r)
		}
	}()
	f()
	fmt.Println(name, "ok")
}

func main() {
	// Alphabet validation panics use go's exact text.
	try("short", func() { base32.NewEncoding("ABCDEFGHIJKLMNOPQRSTUVWXYZ23456") })
	try("long", func() { base32.NewEncoding("ABCDEFGHIJKLMNOPQRSTUVWXYZ2345678") })
	try("newline", func() {
		base32.NewEncoding("ABCDEFGHIJKLMNOPQRSTUVWXYZ23456\n")
	})
	try("cr", func() {
		base32.NewEncoding("ABCDEFGHIJKLMNOPQRSTUVWXYZ2345\r7")
	})
	try("duplicate", func() {
		base32.NewEncoding("AACDEFGHIJKLMNOPQRSTUVWXYZ234567")
	})

	// WithPadding rejects out-of-range, newline, and in-alphabet padding.
	try("pad-low", func() { base32.StdEncoding.WithPadding(-2) })
	try("pad-nl", func() { base32.StdEncoding.WithPadding('\n') })
	try("pad-cr", func() { base32.StdEncoding.WithPadding('\r') })
	try("pad-high", func() { base32.StdEncoding.WithPadding(0x100) })
	try("pad-used", func() { base32.StdEncoding.WithPadding('A') })
	try("pad-hex-used", func() { base32.HexEncoding.WithPadding('7') })

	// WithPadding returns a copy, so the singleton is unchanged.
	alt := base32.StdEncoding.WithPadding('-')
	fmt.Println(base32.StdEncoding.EncodeToString([]byte("foobar")))
	fmt.Println(alt.EncodeToString([]byte("foobar")))
	fmt.Println(base32.HexEncoding.EncodeToString([]byte("foobar")))

	// A nil Encoding dereferences like go's nil receiver.
	var nilEnc *base32.Encoding
	try("nil-encode", func() { nilEnc.EncodeToString([]byte("x")) })
	try("nil-decode", func() { nilEnc.DecodeString("MY======") })
	try("nil-len", func() { nilEnc.EncodedLen(5) })
	try("nil-pad", func() { nilEnc.WithPadding('=') })

	// NoPadding is a valid padding argument and disables the filler.
	raw := base32.StdEncoding.WithPadding(base32.NoPadding)
	fmt.Println(raw.EncodeToString([]byte("f")))
	fmt.Println(raw.EncodeToString([]byte("fo")))
	fmt.Println(raw.EncodeToString([]byte("foo")))
	fmt.Println(raw.EncodeToString([]byte("foob")))
	fmt.Println(raw.EncodeToString([]byte("fooba")))
}
