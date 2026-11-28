// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
	"io"
	"strings"
)

func main() {
	r := strings.NewReader("hello world")
	var b bytes.Buffer
	n, err := io.CopyN(&b, r, 5)
	fmt.Println("copyn exact:", n, err, b.String())

	var b2 bytes.Buffer
	n, err = io.CopyN(&b2, r, 100)
	fmt.Println("copyn short:", n, err, b2.String())

	var b3 bytes.Buffer
	n, err = io.CopyN(&b3, strings.NewReader("xyz"), 0)
	fmt.Println("copyn zero:", n, err, b3.String())

	buf := make([]byte, 5)
	n2, err := io.ReadFull(strings.NewReader("abcdef"), buf)
	fmt.Println("readfull:", n2, err, string(buf))

	buf2 := make([]byte, 4)
	n3, err := io.ReadFull(strings.NewReader("ab"), buf2)
	fmt.Println("readfull short:", n3, err, string(buf2[:n3]))

	buf3 := make([]byte, 3)
	n4, err := io.ReadFull(strings.NewReader(""), buf3)
	fmt.Println("readfull empty:", n4, err, io.EOF == err)

	buf4 := make([]byte, 0)
	n5, err := io.ReadFull(strings.NewReader("x"), buf4)
	fmt.Println("readfull zerobuf:", n5, err)

	buf5 := make([]byte, 2)
	n6, err := io.ReadAtLeast(strings.NewReader("abc"), buf5, 5)
	fmt.Println("readatleast shortbuf:", n6, err, io.ErrShortBuffer == err)

	buf6 := make([]byte, 6)
	n7, err := io.ReadAtLeast(strings.NewReader("abcdef"), buf6, 3)
	fmt.Println("readatleast min:", n7, err, string(buf6))

	buf7 := make([]byte, 6)
	n8, err := io.ReadAtLeast(strings.NewReader("ab"), buf7, 4)
	fmt.Println("readatleast partial:", n8, err, io.ErrUnexpectedEOF == err)

	src := strings.NewReader("discard me")
	nd, err := io.Copy(io.Discard, src)
	fmt.Println("discard:", nd, err)

	fmt.Println("sentinels:", io.EOF.Error(), io.ErrUnexpectedEOF.Error(), io.ErrShortBuffer.Error())
	fmt.Println("unexpected is not eof:", io.ErrUnexpectedEOF == io.EOF)
}
