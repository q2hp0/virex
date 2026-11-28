// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	s := "hello"
	t := s + ", world"
	fmt.Println(t, len(t))
	fmt.Println(s[0], s[1], s[4])
	fmt.Printf("%c%c%c\n", s[0], s[1], s[4])
	fmt.Println("tab\tnewline\nquote\"")
	fmt.Println(`raw\string`)
}
