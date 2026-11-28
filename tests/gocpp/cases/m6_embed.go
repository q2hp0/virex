// contributor: zenobiatranoss
package main

import "fmt"

type Base struct {
	ID   int
	Name string
}

func (b Base) Label() string    { return fmt.Sprint(b.ID, ":", b.Name) }
func (b *Base) Rename(s string) { b.Name = s }

type Point struct{ X, Y int }

func (p Point) Sum() int { return p.X + p.Y }

type User struct {
	Base
	Point
	Extra string
}

type Node struct {
	*Base
	Next *Node
}

type A struct{ N int }

func (a A) Get() int { return a.N }

type B struct{ A }

type C struct{ B }

func main() {
	u := User{Base: Base{ID: 7, Name: "alice"}, Point: Point{3, 4}, Extra: "x"}
	fmt.Println(u.ID, u.Name, u.X, u.Y, u.Extra)
	fmt.Println(u.Label(), u.Sum())
	u.Rename("bob")
	fmt.Println(u.Name, u.Base.Name)
	u.ID = 9
	u.Point.X = 30
	fmt.Println(u.Base.ID, u.Point.X)

	b := Base{1, "root"}
	n := Node{Base: &b}
	fmt.Println(n.ID, n.Name)
	n.Rename("tip")
	fmt.Println(b.Name)

	c := C{B{A{42}}}
	fmt.Println(c.N, c.Get(), c.B.A.N)

	up := &u
	fmt.Println(up.ID, up.Label())
	up.ID = 11
	fmt.Println(u.ID)
}
