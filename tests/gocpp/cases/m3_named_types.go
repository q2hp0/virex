// contributor: zenobiatranoss
package main

import "fmt"

type ID int
type IDs []ID
type Set map[string]bool
type Pair [2]int
type Score float64
type Label string

func (i ID) double() ID            { return i * 2 }
func (i *ID) bump()                { *i = *i + 1 }
func (s Set) has(k string) bool    { return s[k] }
func (s Set) put(k string, v bool) { s[k] = v }

func (ids IDs) total() ID {
	var sum ID
	for _, v := range ids {
		sum = sum + v
	}
	return sum
}

func (p Pair) sum() int { return p[0] + p[1] }

func (s Score) half() Score { return s / 2 }

func (l Label) upper() Label {
	b := []byte(l)
	for i := 0; i < len(b); i++ {
		if b[i] >= 'a' && b[i] <= 'z' {
			b[i] = b[i] - 32
		}
	}
	return Label(b)
}

func main() {
	var a ID = 7
	fmt.Println(a, a.double())
	a.bump()
	fmt.Println(a, ID(9), int(a))

	var b IDs = []ID{1, 2, 3}
	fmt.Println(b, len(b), b[1], b.total())
	b = append(b, 4)
	fmt.Println(b, len(b))
	var c IDs = b[1:3]
	fmt.Println(c, len(c), cap(c))
	fmt.Println(IDs([]ID{5, 6}))
	mk := make(IDs, 2)
	mk[0] = 8
	fmt.Println(mk, len(mk), cap(mk))

	var s Set = map[string]bool{"x": true, "y": false}
	fmt.Println(s, len(s), s.has("x"), s.has("z"))
	s.put("z", true)
	s["w"] = true
	delete(s, "y")
	fmt.Println(s, len(s))
	fmt.Println(Set(map[string]bool{"q": true}))

	var p Pair = [2]int{4, 5}
	fmt.Println(p, p.sum(), p[0], len(p))
	var q Pair
	q[0] = 10
	fmt.Println(q)

	var f Score = 1.5
	fmt.Println(f, f.half(), float64(f))
	var g Score = 3
	fmt.Println(g)

	var l Label = "AbC"
	fmt.Println(l, l.upper(), string(l), len(l))

	var m map[string]bool = s
	fmt.Println(len(m))
	var n Set = m
	fmt.Println(n.has("x"))
}
