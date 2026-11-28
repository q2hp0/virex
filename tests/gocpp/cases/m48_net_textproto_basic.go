// contributor: zenobiatranoss
package main

import (
	"fmt"
	"net/textproto"
)

func main() {
	fmt.Println(textproto.CanonicalMIMEHeaderKey("accept-encoding"))
	fmt.Println(textproto.CanonicalMIMEHeaderKey("content-type"))
	fmt.Println(textproto.CanonicalMIMEHeaderKey("X-Custom-header"))
	fmt.Println(textproto.CanonicalMIMEHeaderKey("a-b-c"))
	fmt.Println(textproto.TrimString("  \thello world\r\n "))
	fmt.Println(textproto.TrimString(""))
	fmt.Println(textproto.TrimString("abc"))
	b := textproto.TrimBytes([]byte(" \t\r\nabc\n\t "))
	fmt.Println(string(b), len(b))
	b2 := textproto.TrimBytes([]byte(""))
	fmt.Println(len(b2))
}
