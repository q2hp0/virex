// contributor: zenobiatranoss
package main

import (
	"bytes"
	"encoding/pem"
	"fmt"
)

func main() {
	b := pem.EncodeToMemory(&pem.Block{Type: "TEST", Bytes: []byte("hi")})
	fmt.Print(string(b))
	p, rest := pem.Decode(b)
	fmt.Println(p == nil, len(rest), p.Type, string(p.Bytes))

	b2 := pem.EncodeToMemory(&pem.Block{Type: "CERT", Headers: map[string]string{"A": "1"}, Bytes: []byte("hello")})
	fmt.Print(string(b2))
	p2, rest2 := pem.Decode(b2)
	fmt.Println(p2 == nil, len(rest2))
	fmt.Println(p2.Type, p2.Headers["A"], string(p2.Bytes))

	p3, rest3 := pem.Decode([]byte("junk"))
	fmt.Println(p3 == nil, string(rest3))

	var buf bytes.Buffer
	err := pem.Encode(&buf, &pem.Block{Type: "DATA", Bytes: []byte("abc")})
	fmt.Println(err == nil)
	fmt.Print(buf.String())
}
