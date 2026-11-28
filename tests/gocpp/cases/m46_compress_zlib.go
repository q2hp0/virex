// contributor: zenobiatranoss
package main

import (
	"bytes"
	"compress/zlib"
	"fmt"
	"io"
)

func main() {
	var b bytes.Buffer
	w := zlib.NewWriter(&b)
	_, _ = w.Write([]byte("hello zlib"))
	_ = w.Close()
	r, err := zlib.NewReader(&b)
	fmt.Println(err == nil)
	data, _ := io.ReadAll(r)
	_ = r.Close()
	fmt.Println(string(data))
}
