// contributor: zenobiatranoss
package main

import "fmt"

type Point struct{ x, y int }

func main() {
	s := []int{1, 2, 3}
	clear(s)
	fmt.Println(len(s), cap(s) >= 3, s)

	b := []byte("abc")
	clear(b)
	fmt.Println(string(b), len(b))

	ps := []Point{{1, 2}, {3, 4}}
	clear(ps)
	fmt.Println(ps[0].x, ps[0].y, ps[1].x, ps[1].y, len(ps))

	m := map[string]int{"a": 1, "b": 2}
	clear(m)
	fmt.Println(len(m), m["a"])
	m["c"] = 3
	fmt.Println(len(m), m["c"])
	clear(m)
	fmt.Println(len(m))

	var n map[string]int
	clear(n)
	fmt.Println(n == nil)

	var t []int
	clear(t)
	fmt.Println(len(t), t == nil)

	u := []int{}
	clear(u)
	fmt.Println(len(u), u != nil)
}
