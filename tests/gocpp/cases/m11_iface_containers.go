// contributor: zenobiatranoss
package main

import "fmt"

type Animal interface {
	Sound() string
}

type Dog struct{ name string }

func (d Dog) Sound() string { return d.name + ":woof" }

type Cat struct{ name string }

func (c *Cat) Sound() string { return c.name + ":meow" }

type Zoo struct {
	star Animal
	all  []Animal
	byID map[string]Animal
}

func pick(which int) Animal {
	if which == 0 {
		return Dog{name: "rex"}
	}
	return &Cat{name: "tom"}
}

func chorus(as ...Animal) string {
	out := ""
	for _, a := range as {
		out += a.Sound() + ";"
	}
	return out
}

func echo(a Animal) Animal {
	return a
}

func main() {
	z := Zoo{
		star: Dog{name: "spot"},
		all:  []Animal{Dog{name: "a"}, &Cat{name: "b"}},
		byID: map[string]Animal{"x": Dog{name: "c"}, "y": &Cat{name: "d"}},
	}
	fmt.Println(z.star.Sound())
	for _, a := range z.all {
		fmt.Println(a.Sound())
	}
	fmt.Println(z.byID["x"].Sound(), z.byID["y"].Sound())

	fmt.Println(pick(0).Sound(), pick(1).Sound())

	fmt.Println(chorus())
	fmt.Println(chorus(Dog{name: "e"}, &Cat{name: "f"}))
	list := []Animal{Dog{name: "g"}, &Cat{name: "h"}}
	fmt.Println(chorus(list...))

	fmt.Println(echo(Dog{name: "i"}).Sound())

	var a Animal = Dog{name: "j"}
	fmt.Println(a)
	fmt.Printf("%v %s\n", a, a.Sound())

	z.star = &Cat{name: "k"}
	fmt.Println(z.star.Sound())
	z.all = append(z.all, Dog{name: "l"})
	fmt.Println(len(z.all), z.all[len(z.all)-1].Sound())

	var nilAnimal Animal
	z.star = nilAnimal
	fmt.Println(z.star == nil)

	v, ok := z.byID["x"]
	fmt.Println(ok, v.Sound())
	_, ok = z.byID["missing"]
	fmt.Println(ok)
}
