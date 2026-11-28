// contributor: zenobiatranoss
package main

import (
	"fmt"
	"unicode"
)

func main() {
	fmt.Println(unicode.IsLetter('A'), unicode.IsLetter('é'), unicode.IsLetter('1'))
	fmt.Println(unicode.IsDigit('3'), unicode.IsDigit('a'))
	fmt.Println(unicode.IsSpace(' '), unicode.IsSpace('\n'), unicode.IsSpace('a'))
	fmt.Println(unicode.IsUpper('A'), unicode.IsUpper('a'))
	fmt.Println(unicode.IsLower('a'), unicode.IsLower('A'))
	fmt.Println(unicode.IsPunct('.'), unicode.IsPunct('a'))
	fmt.Println(unicode.IsControl('\n'), unicode.IsControl('a'))
	fmt.Println(unicode.IsPrint('a'), unicode.IsPrint('\n'))
	fmt.Println(unicode.ToUpper('a'), unicode.ToLower('A'), unicode.ToTitle('a'))
}
