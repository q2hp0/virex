// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
	"path"
	"path/filepath"
	"unicode/utf16"
	"unicode/utf8"
)

func main() {
	fmt.Println("consts", utf8.RuneError, utf8.RuneSelf, utf8.MaxRune,
		utf8.UTFMax)

	// Valid, RuneCount, and RuneCountInString over good and bad input.
	good := "héllo, 世界"
	bad := string([]byte{'h', 0xff, 'i'})
	overlong := string([]byte{0xc0, 0xaf})
	surrogate := string([]byte{0xed, 0xa0, 0x80})
	truncated := string([]byte{0xe2, 0x82})
	fmt.Println("valid", utf8.ValidString(good), utf8.ValidString(bad),
		utf8.ValidString(overlong), utf8.ValidString(surrogate),
		utf8.ValidString(truncated), utf8.ValidString(""))
	fmt.Println("validb", utf8.Valid([]byte(good)), utf8.Valid([]byte(bad)))
	fmt.Println("count", utf8.RuneCountInString(good),
		utf8.RuneCount([]byte(good)), utf8.RuneCount([]byte(bad)))

	// DecodeRune and DecodeRuneInString, including the error cases.
	for _, s := range []string{"", "A", "é", "世", "😀", bad, truncated,
		overlong, surrogate} {
		r, n := utf8.DecodeRuneInString(s)
		r2, n2 := utf8.DecodeRune([]byte(s))
		fmt.Println("decode", r, n, r2, n2)
	}

	// DecodeLastRune walks backward through the same set.
	for _, s := range []string{"", "A", "é", "世", "😀", bad, truncated,
		"aé世😀"} {
		r, n := utf8.DecodeLastRuneInString(s)
		r2, n2 := utf8.DecodeLastRune([]byte(s))
		fmt.Println("last", r, n, r2, n2)
	}

	// FullRune and RuneStart.
	for _, s := range []string{"", "A", "é", truncated, overlong} {
		fmt.Println("full", utf8.FullRuneInString(s), utf8.FullRune([]byte(s)))
	}
	for _, b := range []byte{0x41, 0x80, 0xbf, 0xc0, 0xe2, 0xf0, 0xff} {
		fmt.Println("start", b, utf8.RuneStart(b))
	}

	// RuneLen and ValidRune.
	for _, r := range []rune{-1, 0, 'A', 0x7f, 0x80, 0x7ff, 0x800, 0xd800,
		0xdfff, 0xe000, 0xffff, 0x10000, 0x10ffff, 0x110000} {
		fmt.Println("rlen", r, utf8.RuneLen(r), utf8.ValidRune(r))
	}

	// EncodeRune and AppendRune.
	for _, r := range []rune{'A', 'é', '世', '😀', -1, 0xd800, 0x110000} {
		p := make([]byte, 4)
		n := utf8.EncodeRune(p, r)
		q := utf8.AppendRune([]byte("x"), r)
		fmt.Println("encode", r, n, p[:n], q)
	}

	// utf16 conversion and helpers.
	runes := []rune{'A', 'é', '世', '😀', -1, 0xd800}
	words := utf16.Encode(runes)
	fmt.Println("u16enc", words)
	fmt.Println("u16dec", utf16.Decode(words))
	fmt.Println("u16dec2", utf16.Decode([]uint16{0xd83d, 0xde00, 0x41,
		0xd800, 0x41, 0xdc00}))
	for _, r := range []rune{-1, 0, 'A', 0xd7ff, 0xd800, 0xdfff, 0xe000,
		0xffff, 0x10000, 0x10ffff, 0x110000} {
		r1, r2 := utf16.EncodeRune(r)
		fmt.Println("u16rune", r, r1, r2, utf16.IsSurrogate(r),
			utf16.RuneLen(r), utf16.DecodeRune(r1, r2))
	}
	app := utf16.AppendRune([]uint16{1}, 0x1F600)
	app = utf16.AppendRune(app, 0xd800)
	app = utf16.AppendRune(app, 'z')
	fmt.Println("u16app", app)

	// path package.
	for _, p := range []string{"", ".", "/", "a/b/c", "a//b/", "/a/b/",
		"../a", "a/./b/../c"} {
		d, f := path.Split(p)
		fmt.Println("split", p, d, f, path.Clean(p), path.Base(p),
			path.Dir(p), path.Ext(p), path.IsAbs(p))
	}
	fmt.Println("join", path.Join("a", "b", "../c", ""), path.Join(),
		path.Join("/a", "//b"))
	for _, c := range [][2]string{
		{"abc", "abc"}, {"a*", "abc"}, {"a?", "ab"}, {"*", "abc"},
		{"a[b-d]c", "abc"}, {"a[^b]c", "abc"}, {"[", "x"},
		{"a\\*b", "a*b"}, {"*/b", "a/b"},
	} {
		ok, err := path.Match(c[0], c[1])
		fmt.Println("match", c[0], c[1], ok, err,
			errors.Is(err, path.ErrBadPattern))
	}
	ok, err := filepath.Match("[", "x")
	fmt.Println("fmatch", ok, err, errors.Is(err, filepath.ErrBadPattern),
		errors.Is(err, path.ErrBadPattern))
}
