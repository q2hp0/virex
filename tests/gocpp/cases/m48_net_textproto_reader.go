// contributor: zenobiatranoss
package main

import (
	"bufio"
	"fmt"
	"net/textproto"
	"strings"
)

func main() {
	r := textproto.NewReader(bufio.NewReader(strings.NewReader("hello\r\nworld\n")))
	l1, err := r.ReadLine()
	fmt.Println(l1, err == nil)
	l2, err := r.ReadLine()
	fmt.Println(l2, err == nil)

	r2 := textproto.NewReader(bufio.NewReader(strings.NewReader("Host: example.com\r\nContent-Type: text/plain\r\nX-Test: a\r\n\tb\r\n\r\nbody")))
	h, err := r2.ReadMIMEHeader()
	fmt.Println(err == nil)
	fmt.Println(h.Get("Host"))
	fmt.Println(h.Get("Content-Type"))
	fmt.Println(h.Get("X-Test"))
	fmt.Println(len(h))

	r3 := textproto.NewReader(bufio.NewReader(strings.NewReader("A: 1\r\nB: 2\r\n")))
	h2, err := r3.ReadMIMEHeader()
	fmt.Println(err == nil)
	fmt.Println(h2.Get("A"), h2.Get("B"), len(h2))
}
