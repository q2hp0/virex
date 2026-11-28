// contributor: zenobiatranoss
package main

import (
	"bytes"
	"compress/lzw"
	"fmt"
	"io"
)

func main() {
	var b bytes.Buffer
	w := lzw.NewWriter(&b, lzw.LSB, 8)
	_, _ = w.Write([]byte("hello lzw"))
	_ = w.Close()
	r := lzw.NewReader(&b, lzw.LSB, 8)
	data, _ := io.ReadAll(r)
	_ = r.Close()
	fmt.Println(string(data))
}
