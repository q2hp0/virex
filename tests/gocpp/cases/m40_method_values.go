// contributor: zenobiatranoss
package main

import (
	"bytes"
	"errors"
	"fmt"
	"log"
	"strings"
	"sync"
	"time"
)

type Point struct{ x, y int }

func (p Point) Sum() int    { return p.x + p.y }
func (p *Point) AddX(v int) { p.x += v }

type Inner struct{ v int }

func (i Inner) V() int { return i.v }
func (i *Inner) Inc()  { i.v++ }

type Outer struct{ Inner }

type I interface{ M() int }

type T struct{ n int }

func (t T) M() int { return t.n }

type Counter interface{ Add(int) int }

type Box struct{ n int }

func (b *Box) Add(v int) int { b.n += v; return b.n }

func sum(xs ...int) int {
	s := 0
	for _, x := range xs {
		s += x
	}
	return s
}

func main() {
	p := Point{2, 3}
	sumM := p.Sum
	fmt.Println(sumM())

	p.AddX(10)
	fmt.Println(p.Sum())
	add := p.AddX
	add(5)
	fmt.Println(p.x)

	sumE := Point.Sum
	addE := (*Point).AddX
	p2 := Point{1, 1}
	fmt.Println(sumE(p2))
	addE(&p2, 4)
	fmt.Println(p2.x)

	o := Outer{Inner{7}}
	vf := o.V
	incf := o.Inc
	fmt.Println(vf())
	incf()
	fmt.Println(o.v)
	po := &Outer{Inner{3}}
	vfp := po.V
	incp := po.Inc
	fmt.Println(vfp())
	incp()
	fmt.Println(po.v)

	pp := &Point{5, 6}
	ps := pp.Sum
	pa := pp.AddX
	fmt.Println(ps())
	pa(2)
	fmt.Println(pp.x)

	var i I = T{42}
	im := i.M
	fmt.Println(im())

	ie := I.M
	fmt.Println(ie(i))

	var c Counter = &Box{1}
	cadd := c.Add
	fmt.Println(cadd(4))

	e := errors.New("boom")
	es := e.Error
	fmt.Println(es())
	ee := error.Error
	fmt.Println(ee(e))

	fsum := sum
	fmt.Println(fsum(1, 2, 3))
	fmt.Println(fsum([]int{4, 5}...))

	t := time.Date(2020, time.January, 2, 3, 4, 5, 0, time.UTC)
	yf := t.Year
	fmt.Println(yf())
	sf := t.String
	fmt.Println(sf() != "")
	ym := time.Time.Month
	fmt.Println(ym(t))
	ds := (2 * time.Second).String
	fmt.Println(ds())

	var b strings.Builder
	ws := b.WriteString
	ws("ab")
	wb := b.Write
	wb([]byte("cd"))
	strf := b.String
	fmt.Println(strf())
	lenf := b.Len
	fmt.Println(lenf())

	wse := (*strings.Builder).WriteString
	var b2 strings.Builder
	wse(&b2, "xy")
	fmt.Println(b2.String())

	var buf bytes.Buffer
	buf.WriteString("hi")
	bs := buf.String
	fmt.Println(bs())
	wt := buf.WriteTo
	var out strings.Builder
	n, _ := wt(&out)
	fmt.Println(n, out.String())

	r := strings.NewReader("abcd")
	rf := r.Read
	pbuf := make([]byte, 2)
	n2, _ := rf(pbuf)
	fmt.Println(n2, string(pbuf))
	lf := r.Len
	fmt.Println(lf())

	br := bytes.NewReader([]byte("xy"))
	brf := br.Read
	pbuf2 := make([]byte, 1)
	n3, _ := brf(pbuf2)
	fmt.Println(n3, string(pbuf2))

	r2 := strings.NewReader("w1")
	r2wt := r2.WriteTo
	var out2 strings.Builder
	r2wt(&out2)
	fmt.Println(out2.String())

	br2 := bytes.NewReader([]byte("w2"))
	br2wt := br2.WriteTo
	var out3 strings.Builder
	br2wt(&out3)
	fmt.Println(out3.String())

	var mu sync.Mutex
	lock := mu.Lock
	unlock := mu.Unlock
	lock()
	unlock()
	tl := mu.TryLock
	fmt.Println(tl())
	mu.Unlock()

	var once sync.Once
	dof := once.Do
	count := 0
	dof(func() { count++ })
	dof(func() { count++ })
	fmt.Println(count)

	var wg sync.WaitGroup
	addwg := wg.Add
	donewg := wg.Done
	waitwg := wg.Wait
	addwg(1)
	go func() { donewg() }()
	waitwg()
	fmt.Println("wg")

	var lbuf bytes.Buffer
	lg := log.New(&lbuf, "", 0)
	lpf := lg.Printf
	lpf("hi %s %d", "x", 3)
	fmt.Print(lbuf.String())

	var lbuf2 bytes.Buffer
	lg2 := log.New(&lbuf2, "", 0)
	lp := lg2.Print
	lp("a", "b")
	fmt.Print(lbuf2.String())

	fmt.Println("done")
}
