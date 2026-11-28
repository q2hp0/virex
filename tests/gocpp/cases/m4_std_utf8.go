// contributor: zenobiatranoss
package main

import (
	"fmt"
	"unicode/utf8"
)

func main() {
	s := "Go ♥"
	fmt.Println(utf8.RuneCountInString(s))
	fmt.Println(utf8.ValidString(s))
	fmt.Println(utf8.ValidString(string([]byte{0xff})))
	fmt.Println(utf8.RuneLen('A'), utf8.RuneLen('♥'), utf8.RuneLen(-1))
}
