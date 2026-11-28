// contributor: zenobiatranoss
package main

import "fmt"

type Box[T any] struct {
	V T
}

type Pair[A any, B any] struct {
	First  A
	Second B
}

func main() {
	b := Box[int]{V: 7}
	fmt.Println(b.V)
	b.V = 12
	fmt.Println(b.V)

	s := Box[string]{V: "hello"}
	fmt.Println(s.V)

	f := Box[float64]{V: 2.5}
	fmt.Println(f.V)

	p := Pair[int, string]{First: 1, Second: "one"}
	fmt.Println(p.First, p.Second)
	p.Second = "uno"
	fmt.Println(p.First, p.Second)

	q := Pair[string, bool]{First: "ok", Second: true}
	fmt.Println(q.First, q.Second)

	var z Box[int]
	fmt.Println(z.V)
	z.V = 3
	fmt.Println(z.V)

	list := []Box[int]{{V: 1}, {V: 2}, {V: 3}}
	total := 0
	for _, item := range list {
		total += item.V
	}
	fmt.Println(total)

	m := map[string]Box[int]{"a": {V: 10}, "b": {V: 20}}
	fmt.Println(m["a"].V + m["b"].V)
}
