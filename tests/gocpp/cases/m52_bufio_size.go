// contributor: zenobiatranoss
package main

import (
	"bufio"
	"bytes"
	"fmt"
	"io"
	"strings"
)

func readerSize(n int) int {
	r := bufio.NewReaderSize(strings.NewReader("x"), n)
	return r.Size()
}

func writerSize(n int) int {
	var b bytes.Buffer
	w := bufio.NewWriterSize(&b, n)
	return w.Size()
}

func main() {
	for _, n := range []int{-3, 0, 1, 15, 16, 17, 32} {
		fmt.Println(readerSize(n))
	}
	for _, n := range []int{-3, 0, 1, 16, 17} {
		fmt.Println(writerSize(n))
	}

	r := bufio.NewReaderSize(strings.NewReader("xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"), 16)
	p, err := r.Peek(16)
	fmt.Println(len(p), err == nil)
	p, err = r.Peek(17)
	fmt.Println(len(p), err == bufio.ErrBufferFull)
	line, isPrefix, err := r.ReadLine()
	fmt.Println(len(line), isPrefix, err == nil)
	n, err := r.Discard(40)
	fmt.Println(n, err == io.EOF)
	fmt.Println(r.Buffered(), r.Size())

	var b bytes.Buffer
	w := bufio.NewWriterSize(&b, 8)
	n1, _ := w.WriteString("abcdef")
	fmt.Println(n1, w.Buffered(), w.Available())
	n2, _ := w.WriteString("gh")
	fmt.Println(n2, w.Buffered(), w.Available())
	w.Flush()
	fmt.Printf("%q %d %d\n", b.String(), w.Buffered(), w.Available())

	var big bytes.Buffer
	bw := bufio.NewWriterSize(&big, 8)
	bw.WriteString("0123456789")
	fmt.Println(bw.Buffered(), bw.Available())
	bw.Flush()
	fmt.Printf("%q\n", big.String())
}
