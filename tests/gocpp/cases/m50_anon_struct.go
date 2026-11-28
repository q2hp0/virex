// contributor: zenobiatranoss
package main

import "fmt"

type Holder struct {
	P struct{ X int }
}

func zero[T any]() T {
	var z T
	return z
}

func show(p struct {
	Name string
	Age  int
}) {
	fmt.Println(p)
}

func makePoint(x, y int) struct {
	X int
	Y int
} {
	return struct {
		X int
		Y int
	}{x, y}
}

func main() {
	var p struct {
		Name string
		Age  int
	}
	p.Name = "ada"
	p.Age = 36
	fmt.Println(p)

	var q struct {
		Name string
		Age  int
	}
	q = p
	fmt.Println(q)

	show(struct {
		Name string
		Age  int
	}{Name: "grace", Age: 45})

	pt := makePoint(2, 3)
	fmt.Println(pt.X, pt.Y)

	nested := struct {
		Name string
		Meta struct {
			Tag string
			N   int
		}
	}{Name: "n", Meta: struct {
		Tag string
		N   int
	}{Tag: "t", N: 7}}
	fmt.Println(nested.Meta.Tag, nested.Meta.N)

	items := []struct{ V int }{
		struct{ V int }{1},
		struct{ V int }{2},
	}
	fmt.Println(items[0].V, items[1].V)

	m := map[string]struct{ V int }{"a": struct{ V int }{V: 9}}
	fmt.Println(m["a"].V)

	h := Holder{P: struct{ X int }{X: 4}}
	fmt.Println(h.P.X)

	fmt.Println(zero[struct{ X int }]())
}
