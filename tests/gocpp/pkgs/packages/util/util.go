package util

import (
	"fmt"

	_ "example.com/packages/side"
)

var Counter int

func init() {
	Counter = 10
	fmt.Println("util init", Counter)
}

type Point struct {
	X, Y int
}

func (p Point) Sum() int { return p.X + p.Y }

func (p *Point) Move(dx, dy int) {
	p.X += dx
	p.Y += dy
}

func New(x, y int) Point { return Point{X: x, Y: y} }
