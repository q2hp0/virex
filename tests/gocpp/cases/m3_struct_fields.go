// contributor: zenobiatranoss
package main

import "fmt"

type Point struct {
	X, Y   int
	Label  string
	Active bool
}

func main() {
	a := Point{X: 1, Label: "one", Active: true}
	fmt.Println(a)
	b := Point{2, 3, "two", false}
	fmt.Println(b)
	fmt.Println(a.X, a.Y, a.Label, a.Active)

	a.X = 10
	a.Label = "ten"
	fmt.Println(a)

	var z Point
	fmt.Println(z)
	fmt.Println(Point{})
}
