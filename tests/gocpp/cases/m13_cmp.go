// contributor: zenobiatranoss
package main

import (
	"cmp"
	"fmt"
)

func main() {
	fmt.Println(cmp.Compare(1, 2), cmp.Compare(2, 2), cmp.Compare(3, 2))
	fmt.Println(cmp.Compare("a", "b"), cmp.Compare("b", "b"), cmp.Compare("c", "b"))
	fmt.Println(cmp.Less(1, 2), cmp.Less(2, 1), cmp.Less(2, 2))
	fmt.Println(cmp.Or(0, 0, 7, 9))
	fmt.Println(cmp.Or("", "", "hi"))
	fmt.Println(cmp.Or(false, false, true))
	var p *int
	q := 5
	fmt.Println(cmp.Or(p, &q) != nil)
}
