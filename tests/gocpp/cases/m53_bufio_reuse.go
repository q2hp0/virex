// contributor: zenobiatranoss
package main

import (
	"bufio"
	"bytes"
	"fmt"
	"strings"
)

func main() {
	r := bufio.NewReaderSize(strings.NewReader("abcdefghijklmnopqrstuvwxyz"), 32)
	r.Peek(1)
	r2 := bufio.NewReaderSize(r, 16)
	fmt.Println(r2 == r, r2.Size(), r2.Buffered())
	r3 := bufio.NewReaderSize(r, 64)
	fmt.Println(r3 == r, r3.Size(), r3.Buffered())

	r4 := bufio.NewReaderSize(strings.NewReader("x"), 8192)
	r5 := bufio.NewReader(r4)
	fmt.Println(r5 == r4, r5.Size())

	var b bytes.Buffer
	w := bufio.NewWriterSize(&b, 32)
	w.WriteString("abc")
	w2 := bufio.NewWriterSize(w, 16)
	fmt.Println(w2 == w, w2.Size(), w2.Buffered())
	w3 := bufio.NewWriterSize(w, 64)
	fmt.Println(w3 == w, w3.Size(), w3.Buffered())

	var b2 bytes.Buffer
	w4 := bufio.NewWriterSize(&b2, 8192)
	w5 := bufio.NewWriter(w4)
	fmt.Println(w5 == w4, w5.Size())
}
