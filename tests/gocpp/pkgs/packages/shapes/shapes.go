// contributor: zenobiatranoss
package shapes

import "example.com/packages/util"

var Base = 3

func init() { Base = 5 }

type Rect struct {
	A, B util.Point
}

func (r Rect) Area() int {
	return (r.B.X - r.A.X) * (r.B.Y - r.A.Y)
}

func Make(w, h int) Rect {
	return Rect{A: util.New(0, 0), B: util.New(w, h)}
}
