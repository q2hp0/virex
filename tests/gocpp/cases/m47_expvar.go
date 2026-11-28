// contributor: zenobiatranoss
package main

import (
	"expvar"
	"fmt"
)

func main() {
	i := expvar.NewInt("i")
	i.Add(2)
	i.Set(7)
	fmt.Println(i.Value(), i.String())

	f := expvar.NewFloat("f")
	f.Add(1.5)
	f.Set(2.5)
	fmt.Println(f.Value(), f.String())

	s := expvar.NewString("s")
	s.Set("hi")
	fmt.Println(s.Value(), s.String())

	m := expvar.NewMap("mm")
	m.Add("a", 1)
	m.AddFloat("b", 2.5)
	fmt.Println(m.Get("a").String())
	fmt.Println(m.Get("b").String())
	m.Delete("a")
	fmt.Println(m.Get("a") == nil)
	fmt.Println(m.String())

	i2 := expvar.NewInt("i2")
	m.Set("i2", i2)
	i2.Set(9)
	fmt.Println(m.Get("i2").String())

	v := expvar.Get("missing")
	fmt.Println(v == nil)

	g := expvar.Get("i")
	fmt.Println(g.String())
}
