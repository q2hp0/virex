// contributor: zenobiatranoss
package main

import (
	"fmt"
	"path"
)

func main() {
	fmt.Println(path.Clean("a/c"), path.Clean("a//c"), path.Clean("a/c/."), path.Clean("a/c/b/.."))
	fmt.Println(path.Base("/a/b"), path.Base("/"), path.Base(""))
	fmt.Println(path.Dir("/a/b"), path.Dir("/a/"), path.Dir("a"))
	fmt.Println(path.Ext("/a/b.c"), path.Ext("a"))
	fmt.Println(path.IsAbs("/a"), path.IsAbs("a"))
	fmt.Println(path.Join("a", "b", "c"), path.Join("a", "", "b"))
	d, f := path.Split("a/b/c")
	fmt.Println(d, f)
	m, err := path.Match("a*b", "acb")
	fmt.Println(m, err == nil)
	m, err = path.Match("[", "a")
	fmt.Println(m, err != nil)
	fmt.Println(path.ErrBadPattern != nil)
}
