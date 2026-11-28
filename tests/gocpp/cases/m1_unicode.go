// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	r := 'é'
	fmt.Println(r)
	fmt.Println(string(r))
	fmt.Printf("%c %q\n", r, r)

	s := "héllo"
	fmt.Println(len(s))
	fmt.Println(s[1])
	fmt.Println(string(rune(0x1f600)))
}
