// contributor: zenobiatranoss
package main

import (
	"fmt"
	"html"
)

func main() {
	s := `<a>"x"&'y'</a>`
	e := html.EscapeString(s)
	fmt.Println(e)
	fmt.Println(html.UnescapeString(e))
	fmt.Println(html.EscapeString("plain"))
}
