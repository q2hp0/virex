// contributor: zenobiatranoss
package main

import "fmt"

type Box interface {
	Get() any
	Set(v any)
	Name() string
}

type Cell struct{ v any }

func (c *Cell) Get() any     { return c.v }
func (c *Cell) Set(v any)    { c.v = v }
func (c *Cell) Name() string { return "cell" }

type Named interface {
	Name() string
}

func wrap(n Named) any { return n }

func main() {
	var b Box = &Cell{}
	fmt.Println(b.Get())
	b.Set(42)
	fmt.Println(b.Get())
	b.Set("hi")
	fmt.Println(b.Get())

	var b2 Box = &Cell{}
	fmt.Println(b2.Get() == nil)
	b2.Set(nil)
	fmt.Println(b2.Get() == nil)

	w := wrap(&Cell{})
	fmt.Println(w)
	if n, ok := w.(Named); ok {
		fmt.Println(n.Name())
	}
}
