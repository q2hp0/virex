// contributor: zenobiatranoss
package main

import "fmt"

type Handler struct {
	Name string
	F    func(int) int
}

type Base struct {
	Run func(string) string
}

type Derived struct {
	Base
	Extra int
}

func main() {
	h := Handler{Name: "double", F: func(x int) int { return x * 2 }}
	fmt.Println(h.F(21))
	h.F = func(x int) int { return x + 1 }
	fmt.Println(h.F(41))

	d := Derived{Base: Base{Run: func(s string) string { return "run:" + s }}, Extra: 7}
	fmt.Println(d.Run("go"))
	fmt.Println(d.Extra)

	var nilh Handler
	nilh.F = nil
	fmt.Println(nilh.F == nil)
}
