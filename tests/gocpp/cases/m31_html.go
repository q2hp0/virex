// contributor: zenobiatranoss
package main

import (
	"fmt"
	"html"
)

func main() {
	fmt.Println(html.EscapeString(`<a href="x">"Tom & 'Jerry'"</a>`))
	fmt.Println(html.UnescapeString("&lt;a&gt;&amp;&#39;&#34;"))
	fmt.Println(html.UnescapeString("no entities"))
	fmt.Println(html.EscapeString(""))
	fmt.Println(html.UnescapeString("&unknown;"))
}
