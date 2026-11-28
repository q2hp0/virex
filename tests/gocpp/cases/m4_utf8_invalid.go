// contributor: zenobiatranoss
package main

import (
	"fmt"
	"unicode/utf8"
)

func main() {
	cases := []string{
		"abc",
		string([]byte{0xc0, 0x80}),
		string([]byte{0xe0, 0x80, 0x80}),
		string([]byte{0xed, 0xa0, 0x80}),
		string([]byte{0xf4, 0x90, 0x80, 0x80}),
		string([]byte{0xff}),
		string([]byte{0x80}),
		"caf\xc3\xa9",
	}
	for _, s := range cases {
		fmt.Println(utf8.ValidString(s), utf8.RuneCountInString(s), len(s))
		for i, r := range s {
			fmt.Printf("%d:%U ", i, r)
		}
		fmt.Println()
	}
}
