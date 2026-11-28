// contributor: zenobiatranoss
package stats

import "example.com/crosspkg/mathx"

type Sample struct {
	Name string
	V    mathx.Vec
}

func Total(xs []mathx.Vec) int {
	var t int
	for _, v := range xs {
		t += v.Dot(mathx.Vec{X: 1, Y: 1})
	}
	return t
}

func Build() []Sample {
	return []Sample{
		{Name: "a", V: mathx.Vec{X: 1, Y: 2}},
		{Name: "b", V: mathx.Vec{X: 3, Y: 4}},
	}
}
