// contributor: zenobiatranoss
package main

import "fmt"

type counter struct {
	n int
}

func (c counter) show(label string) {
	fmt.Println(label, c.n)
}

func (c *counter) bump() {
	c.n++
}

func report(c *counter) {
	fmt.Println("report", c.n)
}

var global counter

func valueCapture() {
	c := counter{1}
	defer c.show("value")
	c.n = 2
	fmt.Println("value body", c.n)
}

func innerBlock() {
	{
		c := counter{5}
		defer c.bump()
		defer report(&c)
		c.n = 7
		fmt.Println("inner", c.n)
	}
}

func pointerCapture() {
	c := counter{1}
	defer c.bump()
	defer report(&c)
	c.n = 3
	fmt.Println("pointer body", c.n)
}

func main() {
	valueCapture()
	innerBlock()
	pointerCapture()
	global = counter{10}
	defer global.bump()
	defer report(&global)
	global.n = 12
	fmt.Println("global body", global.n)
}
