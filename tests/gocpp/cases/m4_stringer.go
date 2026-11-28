// contributor: zenobiatranoss
package main

import "fmt"

type Weekday int

func (d Weekday) String() string {
	if d == 0 {
		return "Sun"
	}
	if d == 1 {
		return "Mon"
	}
	return "?"
}

type Label string

func (l Label) String() string { return "<" + string(l) + ">" }

type Point struct {
	X int
	Y int
}

func (p Point) String() string { return fmt.Sprintf("(%d,%d)", p.X, p.Y) }

type MyErr struct {
	Code int
}

func (e MyErr) Error() string  { return fmt.Sprintf("code %d", e.Code) }
func (e MyErr) String() string { return "not used" }

type IDs []int

func (ids IDs) String() string { return fmt.Sprintf("ids(%d)", len(ids)) }

type Set map[string]bool

func (s Set) String() string { return fmt.Sprintf("set(%d)", len(s)) }

type Box struct {
	N int
}

func (b *Box) String() string { return "box" }

type Plain struct {
	A int
	B int
}

func main() {
	d := Weekday(1)
	fmt.Println(d)
	fmt.Printf("%v %s %d %q %x\n", d, d, d, d, d)
	fmt.Print(d, Weekday(0), "x", d, 5, 6)
	fmt.Println()

	l := Label("hi")
	fmt.Println(l)
	fmt.Printf("%v %s %q\n", l, l, l)

	p := Point{1, 2}
	fmt.Println(p)
	fmt.Printf("%v %s\n", p, p)
	fmt.Println([]Point{{1, 2}, {3, 4}})

	e := MyErr{7}
	fmt.Println(e)
	fmt.Printf("%v %s\n", e, e)

	ids := IDs{1, 2, 3}
	fmt.Println(ids, fmt.Sprint(ids), fmt.Sprintln(ids))
	ids = append(ids, 4)
	fmt.Println(len(ids), ids)

	s := Set{}
	s["a"] = true
	fmt.Println(s, len(s))
	mk := make(Set)
	mk["z"] = true
	fmt.Println(mk, len(mk))

	var w Weekday = 9
	fmt.Println(w, fmt.Sprint(w), fmt.Sprintln(w))

	// a pointer receiver only joins the method set of the pointer, so the value
	// prints as a struct and the address prints through String.
	b := Box{4}
	fmt.Println(b, &b)
	fmt.Printf("%v %s\n", &b, &b)

	// pointers to named basic and collection types keep their String text.
	fmt.Println(&d, &l, &ids, &s)

	// pointers to unnamed composites print with a leading &.
	xs := []int{1, 2}
	arr := [2]int{3, 4}
	m := map[string]int{"k": 5}
	fmt.Println(&xs, &arr, &m)
	var nilp *Plain
	fmt.Println(nilp, nilp == nil)
}
