// contributor: zenobiatranoss
package main

import "fmt"

type A []B

type B struct {
	n    int
	kids A
}

func (b B) total() int {
	t := b.n
	for _, k := range b.kids {
		t += k.total()
	}
	return t
}

func main() {
	b := B{1, A{}}
	b.kids = append(b.kids, B{2, A{}})
	b.kids = append(b.kids, B{3, A{B{4, A{}}}})
	fmt.Println(b.n, len(b.kids), b.kids[0].n, b.total())
	c := b.kids[0:2]
	fmt.Println(len(c), c[1].n)
}
