// contributor: zenobiatranoss
package main

import (
	"archive/tar"
	"bytes"
	"fmt"
	"io"
)

func main() {
	var buf bytes.Buffer
	tw := tar.NewWriter(&buf)
	hdr := &tar.Header{Name: "a.txt", Mode: 0644, Size: int64(len("hello"))}
	err := tw.WriteHeader(hdr)
	fmt.Println(err)
	n, err := tw.Write([]byte("hello"))
	fmt.Println(n, err)
	fmt.Println(tw.Close())

	tr := tar.NewReader(bytes.NewReader(buf.Bytes()))
	for {
		h, err := tr.Next()
		if err == io.EOF {
			break
		}
		if err != nil {
			fmt.Println(err)
			return
		}
		b, err := io.ReadAll(tr)
		fmt.Println(h.Name, h.Size, string(b), err)
	}
}
