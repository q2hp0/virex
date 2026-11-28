// contributor: zenobiatranoss
package main

import (
	"fmt"
	"path/filepath"
)

func main() {
	fmt.Println(filepath.Join("a", "b", "..", "c"))
	fmt.Println(filepath.Clean("/a//b/./c/../d"))
	fmt.Println(filepath.Base("/a/b/c.txt"), filepath.Ext("/a/b/c.txt"))
	fmt.Println(filepath.Dir("/a/b/c.txt"))
	fmt.Println(filepath.Join("", "x", "", "y"))
}
