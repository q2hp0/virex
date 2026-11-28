// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strings"
)

func main() {
	s := "Hello, Go"
	fmt.Println(strings.Contains(s, "Go"), strings.HasPrefix(s, "Hello"),
		strings.HasSuffix(s, "Go!"))
	fmt.Println(strings.Index(s, "Go"), strings.Compare("abc", "abd"))
	fmt.Println(strings.Join([]string{"a", "b", "c"}, "-"))

	parts := strings.Split("a,b,c", ",")
	fmt.Println(parts, len(parts))
	fmt.Println(strings.Fields("  a\t b\n c "))
	fmt.Println(strings.TrimSpace("  hi  "))
	fmt.Println(strings.ToUpper("go"), strings.ToLower("GO"))
	fmt.Println(strings.Repeat("ab", 3))
	fmt.Println(strings.Replace("a-b-c", "-", "+", 2))
}
