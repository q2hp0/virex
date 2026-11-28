// contributor: zenobiatranoss
package main

import "fmt"

// nil is the zero value of a map and a slice, and it has to survive assignment
// to a named result, assignment to a plain variable, and a call argument.

func maybeMap(ok bool) (m map[string]int) {
	if !ok {
		return nil
	}
	m = map[string]int{"a": 1}
	return
}

func maybeSlice(ok bool) (s []int) {
	if !ok {
		return nil
	}
	s = []int{1, 2}
	return
}

func plainMap(ok bool) map[string]int {
	if !ok {
		return nil
	}
	return map[string]int{"b": 2}
}

func plainSlice(ok bool) []int {
	if !ok {
		return nil
	}
	return []int{7}
}

func consume(m map[string]int, s []int) {
	fmt.Println(m == nil, s == nil, len(m), len(s))
}

func main() {
	m := maybeMap(false)
	fmt.Println(m == nil, len(m), m["missing"])

	s := maybeSlice(false)
	fmt.Println(s == nil, len(s), len(append(s, 4)))

	var z map[string]int = nil
	fmt.Println(z == nil, len(z))
	z = nil
	fmt.Println(z == nil)

	var q []int = nil
	fmt.Println(q == nil, len(q))
	q = nil
	fmt.Println(q == nil)

	fmt.Println(plainMap(false) == nil, plainSlice(false) == nil)
	consume(nil, nil)

	live := maybeMap(true)
	fmt.Println(live["a"], len(live))
	xs := maybeSlice(true)
	fmt.Println(xs, len(xs))
	fmt.Println(plainMap(true)["b"], plainSlice(true)[0])
}
