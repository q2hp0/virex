// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strings"
)

type Acc struct {
	total int
	name  string
}

func (a *Acc) Add(xs ...int) int {
	for _, x := range xs {
		a.total += x
	}
	return a.total
}

func (a Acc) Describe(prefix string, extra ...string) string {
	s := prefix + ":" + a.name
	for _, e := range extra {
		s += "/" + e
	}
	return s
}

func sum(xs ...int) int {
	t := 0
	for _, x := range xs {
		t += x
	}
	return t
}

func join(sep string, parts ...string) string {
	return strings.Join(parts, sep)
}

func show(label string, vals ...any) {
	fmt.Print(label, ":")
	for _, v := range vals {
		fmt.Print(" ", v)
	}
	fmt.Println()
}

func apply(f func(...int) int, xs ...int) int {
	return f(xs...)
}

func labels(parts ...string) []string {
	return parts
}

func main() {
	fmt.Println(sum())
	fmt.Println(sum(1))
	fmt.Println(sum(1, 2, 3))
	xs := []int{4, 5, 6}
	fmt.Println(sum(xs...))
	fmt.Println(sum(append(xs, 10)...))

	fmt.Println(join("-"))
	fmt.Println(join("-", "a", "b", "c"))
	parts := []string{"x", "y"}
	fmt.Println(join("+", parts...))

	show("none")
	show("one", 1)
	show("mix", 1, "two", true, nil)

	a := &Acc{name: "acc"}
	fmt.Println(a.Add())
	fmt.Println(a.Add(1, 2))
	fmt.Println(a.Add(3))
	fmt.Println(a.Describe("p"))
	fmt.Println(a.Describe("p", "x", "y"))

	total := func(vs ...int) int {
		s := 0
		for _, v := range vs {
			s += v
		}
		return s
	}
	fmt.Println(total())
	fmt.Println(total(7, 8))
	fmt.Println(apply(total, 1, 2, 3))

	var f func(...int) int = sum
	fmt.Println(f())
	fmt.Println(f(9, 9))

	fmt.Println(labels())
	fmt.Println(labels("a", "b"))
	ls := labels("c", "d")
	fmt.Println(len(ls), ls[0], ls[1])

	var va = func(base int, rest ...string) string {
		return fmt.Sprint(base, rest)
	}
	fmt.Println(va(1))
	fmt.Println(va(2, "x", "y"))

	empty := []int{}
	fmt.Println(sum(empty...), join("z"))
}
