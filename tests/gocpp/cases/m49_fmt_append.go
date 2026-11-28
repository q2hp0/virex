// contributor: zenobiatranoss
package main

import (
	"fmt"
	"os"
)

func main() {
	b := []byte("hi ")
	b = fmt.Append(b, "world", 1)
	fmt.Println(string(b))
	b2 := fmt.Appendln([]byte{}, "a", "b")
	fmt.Print(string(b2))
	b3 := fmt.Appendf([]byte("x:"), "%d-%s", 7, "ok")
	fmt.Println(string(b3))

	h, e1 := os.UserHomeDir()
	c, e2 := os.UserCacheDir()
	g, e3 := os.UserConfigDir()
	fmt.Println(e1 == nil && len(h) > 0)
	fmt.Println(e2 == nil && len(c) > 0)
	fmt.Println(e3 == nil && len(g) > 0)
}
