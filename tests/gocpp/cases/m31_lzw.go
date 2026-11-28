// contributor: zenobiatranoss
package main

import (
	"bytes"
	"compress/lzw"
	"fmt"
	"io"
)

func round(order lzw.Order, litWidth int, s string) {
	var b bytes.Buffer
	w := lzw.NewWriter(&b, order, litWidth)
	n, err := w.Write([]byte(s))
	fmt.Println(n, err == nil)
	fmt.Println(w.Close() == nil)
	r := lzw.NewReader(bytes.NewReader(b.Bytes()), order, litWidth)
	out, err := io.ReadAll(r)
	fmt.Println(string(out), err == nil)
	fmt.Println(r.Close() == nil)
	fmt.Println(len(b.Bytes()) > 0)
}

func main() {
	fmt.Println(lzw.LSB, lzw.MSB)
	round(lzw.LSB, 8, "hello hello hello hello")
	round(lzw.MSB, 8, "msb test data msb test data")
	round(lzw.LSB, 7, "aaaaabbbbbcccccdddddeeeeefffffggggg")
	round(lzw.MSB, 7, "the quick brown fox jumps over the lazy dog")
	// empty
	var b bytes.Buffer
	w := lzw.NewWriter(&b, lzw.LSB, 8)
	fmt.Println(w.Close() == nil)
	r := lzw.NewReader(bytes.NewReader(b.Bytes()), lzw.LSB, 8)
	out, err := io.ReadAll(r)
	fmt.Println(len(out), err == nil)
	r.Close()
}
