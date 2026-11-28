// contributor: zenobiatranoss
package main

import (
	"fmt"
	"net/textproto"
)

func main() {
	h := textproto.MIMEHeader{}
	h.Add("Content-Type", "text/plain")
	h.Add("x-custom", "a")
	h.Add("X-Custom", "b")
	fmt.Println(h.Get("content-type"))
	fmt.Println(h.Get("Content-Type"))
	fmt.Println(len(h.Values("x-custom")))
	fmt.Println(h.Values("x-custom")[0])
	fmt.Println(h.Values("x-custom")[1])
	h.Set("X-Custom", "z")
	fmt.Println(h.Get("x-CUSTOM"))
	fmt.Println(len(h["X-Custom"]))
	fmt.Println(h["X-Custom"][0])
	h.Del("Content-Type")
	fmt.Println(h.Get("Content-Type") == "")
	fmt.Println(len(h))
	h2 := make(textproto.MIMEHeader)
	h2.Set("A", "1")
	v, ok := h2["A"]
	fmt.Println(len(v), ok, v[0])
	_, ok2 := h2["B"]
	fmt.Println(ok2)
	fmt.Println(len(h2))
	h3 := textproto.MIMEHeader{"Host": []string{"example.com"}}
	fmt.Println(h3.Get("host"))
}
