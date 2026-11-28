// contributor: zenobiatranoss
package main

import (
	"bytes"
	"compress/gzip"
	"fmt"
	"io"
)

func main() {
	var b bytes.Buffer
	w := gzip.NewWriter(&b)
	_, _ = w.Write([]byte("hello gzip"))
	_ = w.Close()
	r, err := gzip.NewReader(&b)
	fmt.Println(err == nil)
	data, _ := io.ReadAll(r)
	_ = r.Close()
	fmt.Println(string(data))
}
