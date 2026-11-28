// contributor: zenobiatranoss
package main

import (
	"encoding/hex"
	"fmt"
)

func main() {
	dst := []byte("pre:")
	dst = hex.AppendEncode(dst, []byte("hello"))
	fmt.Println(string(dst))

	out, err := hex.AppendDecode([]byte("got:"), []byte("68656c6c6f"))
	fmt.Println(string(out), err)

	out2, err2 := hex.AppendDecode(nil, []byte("68656c6c6"))
	fmt.Println(string(out2), err2)

	out3, err3 := hex.AppendDecode(nil, []byte("zz"))
	fmt.Println(string(out3), err3)
}
