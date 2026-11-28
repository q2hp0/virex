// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
)

type Adder interface {
	Add(a int64, b int32) int64
	Tag(s string, f float64) string
}

type S struct{}

func (s S) Add(a int64, b int32) int64      { return a + int64(b) }
func (s S) Tag(s2 string, f float64) string { return fmt.Sprintf("%s:%g", s2, f) }

type Namer interface {
	Name() string
}

type Person struct{ name string }

func (p Person) Name() string { return p.name }

type Handler interface {
	Handle(err error, who Namer) string
	Log(prefix string, vals ...any) string
}

type H struct{}

func (h H) Handle(err error, who Namer) string {
	if err != nil {
		return who.Name() + ":" + err.Error()
	}
	return who.Name() + ":ok"
}

func (h H) Log(prefix string, vals ...any) string {
	out := prefix
	for _, v := range vals {
		out += fmt.Sprintf("[%v]", v)
	}
	return out
}

func main() {
	var a Adder = S{}
	fmt.Println(a.Add(3, 4))
	fmt.Println(a.Tag("x", 1.5))

	var h Handler = H{}
	fmt.Println(h.Handle(errors.New("boom"), Person{name: "ann"}))
	fmt.Println(h.Handle(nil, Person{name: "bob"}))
	fmt.Println(h.Log("x", 1, "two", 3.5))
	fmt.Println(h.Log("y"))
	extra := []any{7, "z"}
	fmt.Println(h.Log("w", extra...))
}
