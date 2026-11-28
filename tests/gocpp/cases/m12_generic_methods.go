// contributor: zenobiatranoss
package main

import "fmt"

type Counter[T ~int | ~int64] struct {
	Value T
	Step  T
}

func (c Counter[T]) Current() T {
	return c.Value
}

func (c *Counter[T]) Add(n T) {
	c.Value += n * c.Step
}

func (c *Counter[T]) Reset() {
	c.Value = 0
}

func (c Counter[T]) Scaled(f T) T {
	return c.Value * f
}

type Label[T any] struct {
	Text  string
	Extra T
}

func (l Label[T]) Describe() string {
	return l.Text
}

func (l *Label[T]) SetText(s string) {
	l.Text = s
}

func main() {
	c := Counter[int]{Value: 1, Step: 2}
	fmt.Println(c.Current())
	c.Add(3)
	fmt.Println(c.Current())
	fmt.Println(c.Scaled(10))
	c.Reset()
	fmt.Println(c.Current())

	d := Counter[int64]{Value: 100, Step: 5}
	d.Add(4)
	fmt.Println(d.Current())
	fmt.Println(d.Scaled(2))

	l := Label[string]{Text: "start", Extra: "x"}
	fmt.Println(l.Describe())
	l.SetText("changed")
	fmt.Println(l.Describe())
	fmt.Println(l.Extra)

	lp := &l
	lp.SetText("via pointer")
	fmt.Println(lp.Describe())
	fmt.Println(lp.Extra)

	boxes := []Counter[int]{{Value: 1, Step: 1}, {Value: 10, Step: 10}}
	for i := range boxes {
		boxes[i].Add(1)
	}
	for _, b := range boxes {
		fmt.Println(b.Current())
	}
}
