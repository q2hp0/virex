// contributor: zenobiatranoss
package main

import "fmt"

type class struct {
	template int
	x__y     string
}

func (c *class) new(v int) int {
	c.template += v
	return c.template
}

func main() {
	v := class{template: 3, x__y: "k"}
	fmt.Println(v)
	fmt.Println(v.new(2))
	fmt.Println(v)
}
