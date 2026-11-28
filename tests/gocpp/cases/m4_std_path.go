// contributor: zenobiatranoss
package main

import (
	"fmt"
	"path"
)

func main() {
	fmt.Println(path.Join("a", "b", "..", "c"))
	fmt.Println(path.Clean("/a//b/../c"))
	fmt.Println(path.Base("a/b/c.txt"), path.Dir("a/b/c.txt"))
	fmt.Println(path.Ext("a/b/c.txt"))
}
