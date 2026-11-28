// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	text := "héllo"
	b := []byte(text)
	r := []rune(text)
	fmt.Println(b)
	fmt.Println(r)
	fmt.Println(string(b), string(r))
	fmt.Println(len(b), len(r))

	dst := make([]byte, 2)
	fmt.Println(copy(dst, text), dst)

	sub := text[1:3]
	fmt.Println(sub, len(sub))
}
