// contributor: zenobiatranoss
package main

import (
	"cmp"
	"fmt"
)

func main() {
	fmt.Println(cmp.Compare(1, 2), cmp.Compare(2, 2), cmp.Compare(3, 2))
	fmt.Println(cmp.Compare("a", "b"), cmp.Compare("b", "a"), cmp.Compare("a", "a"))
	fmt.Println(cmp.Less(1, 2), cmp.Less(2, 2), cmp.Less("x", "y"))
}
