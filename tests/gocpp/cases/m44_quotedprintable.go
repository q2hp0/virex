// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
	"io"
	"mime/quotedprintable"
	"strings"
)

func enc(s string, bin bool) string {
	var b bytes.Buffer
	w := quotedprintable.NewWriter(&b)
	w.Binary = bin
	_, _ = w.Write([]byte(s))
	_ = w.Close()
	return b.String()
}

func dec(s string) {
	r := quotedprintable.NewReader(strings.NewReader(s))
	b, err := io.ReadAll(r)
	fmt.Printf("%q %v\n", string(b), err == nil)
}

func main() {
	fmt.Println(quotedprintable.NewReader(strings.NewReader("")) != nil)
	var b bytes.Buffer
	fmt.Println(quotedprintable.NewWriter(&b) != nil)

	fmt.Printf("%q\n", enc("hello world", false))
	fmt.Printf("%q\n", enc("hello  \n", false))
	fmt.Printf("%q\n", enc("a=b", false))
	fmt.Printf("%q\n", enc("Now's the time for all folk to come to the aid of their country.", false))
	fmt.Printf("%q\n", enc("a\nb\n", false))
	fmt.Printf("%q\n", enc("a\r\nb\r\n", false))
	fmt.Printf("%q\n", enc("a\nb", true))
	fmt.Printf("%q\n", enc("a\r\nb", true))
	fmt.Printf("%q\n", enc(string([]byte{0, 1, 2, 250, 255}), true))

	dec("hello =3D world\r\n")
	dec("a=0D=0Ab")
	dec("a\r\nb")
	dec("a\nb")
	dec("a=\r\nb")
	dec("a=\nb")
	dec("foo")
	dec("a=20\r\n")
	dec("a \r\n")
	dec("=\r")
	dec("=ZZ\r\n")
	dec("=A\r\n")
}
