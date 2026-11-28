// contributor: zenobiatranoss
package mathx

type Vec struct {
	X, Y int
}

func (v Vec) Dot(o Vec) int { return v.X*o.X + v.Y*o.Y }

func (v *Vec) Scale(k int) {
	v.X *= k
	v.Y *= k
}

func Add(a, b Vec) Vec { return Vec{a.X + b.X, a.Y + b.Y} }

var Origin = Vec{0, 0}
