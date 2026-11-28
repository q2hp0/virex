// contributor: zenobiatranoss
package main

import (
	"fmt"

	"example.com/crosspkg/mathx"
	"example.com/crosspkg/stats"
)

func main() {
	vs := []mathx.Vec{{1, 2}, {3, 4}}
	fmt.Println("total", stats.Total(vs))
	for _, s := range stats.Build() {
		fmt.Println(s.Name, s.V.Dot(mathx.Vec{X: 2, Y: 2}))
	}
	a := mathx.Add(mathx.Vec{X: 1, Y: 1}, mathx.Vec{X: 2, Y: 3})
	a.Scale(3)
	fmt.Println("scaled", a.X, a.Y, mathx.Origin.Dot(a))
	m := map[string]mathx.Vec{"k": mathx.Vec{X: 7, Y: 8}}
	fmt.Println("map", m["k"].Dot(mathx.Vec{X: 1, Y: 1}))
}
