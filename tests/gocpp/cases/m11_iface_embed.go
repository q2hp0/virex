// contributor: zenobiatranoss
package main

import "fmt"

type Namer interface {
	Name() string
	Kind() string
}

type Base struct {
	label string
}

func (b Base) Name() string  { return b.label }
func (b *Base) Kind() string { return "base:" + b.label }

type Derived struct {
	Base
	extra int
}

type PtrDerived struct {
	*Base
	extra int
}

func main() {
	d := Derived{Base: Base{label: "d"}, extra: 1}
	var p Namer = &d
	fmt.Println(p.Name(), p.Kind())

	pd := PtrDerived{Base: &Base{label: "pd"}}
	var q Namer = pd
	fmt.Println(q.Name(), q.Kind())

	var qp Namer = &pd
	fmt.Println(qp.Name(), qp.Kind())

	vals := []Namer{&d, pd, &pd}
	for _, v := range vals {
		fmt.Println(v.Name(), v.Kind())
	}
}
