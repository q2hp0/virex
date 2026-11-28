// contributor: zenobiatranoss
package main

import "fmt"

type Counter struct {
	N   int
	Tag string
}

func (c *Counter) Add(v int) int {
	c.N += v
	return c.N
}

func (c Counter) Value() int {
	return c.N
}

func (c *Counter) Reset() {
	c.N = 0
}

func main() {
	c := Counter{N: 5, Tag: "c"}
	fmt.Println(c.Value())
	fmt.Println(c.Add(3))
	fmt.Println(c)

	p := &c
	fmt.Println(p.Value())
	fmt.Println(p.Add(2))
	(*p).Reset()
	fmt.Println(c)

	items := []Counter{{N: 1}, {N: 2}}
	fmt.Println(items[0].Value())
	fmt.Println(items[1].Add(10))
	fmt.Println(items)

	var blank Counter
	fmt.Println(blank.Value(), blank.Add(4), blank)
}
