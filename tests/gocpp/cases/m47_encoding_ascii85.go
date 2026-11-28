// contributor: zenobiatranoss
package main

import (
	"encoding/ascii85"
	"fmt"
)

func main() {
	src := []byte("hello world!!")
	dst := make([]byte, ascii85.MaxEncodedLen(len(src)))
	n := ascii85.Encode(dst, src)
	fmt.Println(string(dst[:n]))
	dec := make([]byte, len(src)+10)
	nd, ns, err := ascii85.Decode(dec, dst[:n], true)
	fmt.Println(nd, ns, err == nil, string(dec[:nd]))
}
