// contributor: zenobiatranoss
package main

import "fmt"

type Shape interface {
	Area() float64
	Name() string
}

type Circle struct {
	R float64
}

func (c Circle) Area() float64 { return 3 * c.R * c.R }
func (c Circle) Name() string  { return "circle" }

type Rect struct {
	W, H float64
}

func (r *Rect) Area() float64 { return r.W * r.H }
func (r *Rect) Name() string  { return "rect" }

func describe(s Shape) string {
	return fmt.Sprintf("%s:%g", s.Name(), s.Area())
}

func main() {
	var s Shape = Circle{R: 2}
	fmt.Println(describe(s))
	fmt.Println(s.Name(), s.Area())

	r := &Rect{W: 3, H: 4}
	s = r
	fmt.Println(describe(s))

	shapes := []Shape{Circle{R: 1}, &Rect{W: 1, H: 2}}
	for _, sh := range shapes {
		fmt.Println(sh.Name(), sh.Area())
	}

	if c, ok := s.(*Rect); ok {
		fmt.Println("rect", c.W, c.H)
	}

	switch v := s.(type) {
	case Circle:
		fmt.Println("circle", v.R)
	case *Rect:
		fmt.Println("rect", v.W, v.H)
	default:
		fmt.Println("other")
	}

	fmt.Println(s == nil, s != nil)
	var empty Shape
	fmt.Println(empty == nil)
}
