// contributor: zenobiatranoss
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
	fmt.Println("sum", util.Sum([]int{1, 2, 3}))
	fmt.Println("sum64", util.Sum[int64]([]int64{4, 5, 6}))
	fmt.Println("sumf", util.Sum([]float64{0.5, 0.25}))
	fmt.Println("scaled", util.Transform([]int{1, 2, 3},
		func(x int) int { return x * 10 }))
	sumv := util.Sum[int]
	fmt.Println("sumv", sumv([]int{7, 8}))
	add := util.MakeAdder(10)
	fmt.Println("add", add(5))

	stack := util.NewStack[string]()
	stack.Push("a")
	stack.Push("b")
	fmt.Println("len", stack.Len())
	top, ok := stack.Pop()
	fmt.Println("pop", top, ok, stack.Len())
	empty, ok := stack.Pop()
	fmt.Println("pop", empty == "", ok, stack.Len())
	_, ok = stack.Pop()
	fmt.Println("empty", ok)
}
