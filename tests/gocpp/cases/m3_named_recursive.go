// contributor: zenobiatranoss
package main

import "fmt"

type Tree map[string]Tree

func (t Tree) put(k string) Tree {
	if t[k] == nil {
		t[k] = Tree{}
	}
	return t[k]
}

func (t Tree) count() int {
	n := len(t)
	for _, v := range t {
		n += v.count()
	}
	return n
}

type Path []Path

type Node struct {
	name string
	kids Tree
}

type Alias Tree

// a defined pointer type can point at itself, which is a valid recursive type
// because the pointer provides the indirection.
type Link *Link

func main() {
	t := Tree{}
	t["a"] = Tree{}
	t["b"] = Tree{"c": Tree{}}
	fmt.Println(t, len(t), t.count())
	p := t.put("d")
	p["e"] = Tree{}
	fmt.Println(len(t), len(t["d"]))
	var a Path = Path{Path{}, Path{Path{}}}
	fmt.Println(len(a), len(a[0]), len(a[1]))
	n := Node{"root", t}
	fmt.Println(n.name, len(n.kids), n.kids.count())
	var al Alias = Alias(t)
	fmt.Println(len(al), al["a"] == nil)
	fmt.Println(t["zz"] == nil)

	var l Link
	fmt.Println(l == nil)
	lp := Link(&l)
	fmt.Println(lp == nil, *lp == nil)
}
