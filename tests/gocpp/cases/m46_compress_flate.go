// contributor: zenobiatranoss
package main

import (
	"bytes"
	"compress/flate"
	"fmt"
	"io"
)

func main() {
	var b bytes.Buffer
	w, _ := flate.NewWriter(&b, flate.DefaultCompression)
	_, _ = w.Write([]byte("hello flate"))
	_ = w.Close()
	r := flate.NewReader(&b)
	data, _ := io.ReadAll(r)
	_ = r.Close()
	fmt.Println(string(data))
}
