// contributor: zenobiatranoss
package main

import (
	"bytes"
	"encoding/ascii85"
	"encoding/base32"
	"fmt"
	"io"
)

func main() {
	// each preset encoding streams with its own alphabet and padding.
	encs := []*base32.Encoding{
		base32.StdEncoding,
		base32.HexEncoding,
		base32.StdEncoding.WithPadding(base32.NoPadding),
	}
	for i, enc := range encs {
		var sink bytes.Buffer
		w := base32.NewEncoder(enc, &sink)
		n, err := w.Write([]byte("foo"))
		fmt.Println(i, "w1", n, err, sink.String())
		n, err = w.Write([]byte("bar"))
		fmt.Println(i, "w2", n, err, sink.String())
		fmt.Println(i, "close", w.Close(), sink.String())
		fmt.Println(i, "close again", w.Close())

		d := base32.NewDecoder(enc, bytes.NewBufferString(sink.String()))
		out, err := io.ReadAll(d)
		fmt.Println(i, "decode", string(out), err)
	}

	// padding follows the encoding, not the write boundaries.
	var chunked bytes.Buffer
	cw := base32.NewEncoder(base32.StdEncoding, &chunked)
	for _, part := range []string{"f", "oo", "b", "ar"} {
		n, err := cw.Write([]byte(part))
		fmt.Println("chunk", part, n, err)
	}
	fmt.Println("chunked close", cw.Close(), chunked.String())

	// a stream decoder reports corruption and truncation like Go.
	inputs := []string{
		"MZXW6===",
		"MZXW6",
		"!!!!!!!!",
		"MZXW6YTBOI======AAAAAAAA",
		"",
	}
	for i, text := range inputs {
		d := base32.NewDecoder(base32.StdEncoding,
			bytes.NewBufferString(text))
		out, err := io.ReadAll(d)
		fmt.Println("b32 input", i, string(out), err)
	}

	// ascii85 uses the all-zero shortcut and chunks four bytes at a time.
	var b bytes.Buffer
	a85 := ascii85.NewEncoder(&b)
	n, err := a85.Write([]byte("abc"))
	fmt.Println("a85 w1", n, err, b.String())
	n, err = a85.Write([]byte("de"))
	fmt.Println("a85 w2", n, err, b.String())
	n, err = a85.Write([]byte("fghij"))
	fmt.Println("a85 w3", n, err, b.String())
	fmt.Println("a85 close", a85.Close(), b.String())
	fmt.Println("a85 close again", a85.Close())

	// the zero shortcut survives chunked writes.
	var z bytes.Buffer
	zw := ascii85.NewEncoder(&z)
	zw.Write([]byte{0, 0})
	zw.Write([]byte{0, 0})
	fmt.Println("a85 zero", zw.Close(), z.String())

	for i, text := range []string{
		"87cURD]j7BEbo80",
		"87cURD]j7BEbo80~>",
		"z",
		"!",
		"ab~>",
		"ab cd",
	} {
		d := ascii85.NewDecoder(bytes.NewBufferString(text))
		out, err := io.ReadAll(d)
		fmt.Println("a85 input", i, string(out), err)
	}

	// fmt and io.WriteString go through the encoder's Write method.
	var fm bytes.Buffer
	fw := base32.NewEncoder(base32.StdEncoding, &fm)
	fmt.Fprintf(fw, "%d-%s", 7, "z")
	io.WriteString(fw, "!")
	fmt.Println("b32 fmt", fw.Close(), fm.String())
}
