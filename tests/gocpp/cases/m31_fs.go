// contributor: zenobiatranoss
package main

import (
	"fmt"
	"io/fs"
)

func main() {
	fmt.Println(fs.ValidPath("."))
	fmt.Println(fs.ValidPath("a/b/c"))
	fmt.Println(fs.ValidPath("/a"))
	fmt.Println(fs.ValidPath(""))
	fmt.Println(fs.ValidPath("a/../b"))
	fmt.Println(fs.ErrInvalid != nil)
	fmt.Println(fs.ErrNotExist != nil)
	fmt.Println(fs.ErrExist != nil)
	fmt.Println(fs.ErrPermission != nil)
	fmt.Println(fs.ErrClosed != nil)
}
