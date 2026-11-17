package main

import (
	"fmt"

	"example.com/packages/shapes"
	"example.com/packages/util"
)

var total = util.Counter + shapes.Base

func main() {
	fmt.Println("total", total)
	p := util.New(3, 4)
	fmt.Println("sum", p.Sum())
	p.Move(2, 3)
	fmt.Println("moved", p.X, p.Y)
	r := shapes.Make(10, 5)
	fmt.Println("area", r.Area())
	m := map[string]util.Point{
		"a": {X: 1, Y: 2},
		"b": util.New(5, 6),
	}
	for _, k := range []string{"a", "b"} {
		fmt.Println(k, m[k].Sum())
	}
}
