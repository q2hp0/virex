// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/rand"
)

func try(name string, f func()) {
	defer func() {
		if r := recover(); r != nil {
			fmt.Println(name, r)
		}
	}()
	f()
	fmt.Println(name, "ok")
}

func main() {
	// A zero Rand has a nil source, so every method panics with the nil
	// dereference that go reports for the nil interface inside it.
	var zero rand.Rand
	try("zero-intn", func() { zero.Intn(5) })
	try("zero-int63", func() { zero.Int63() })
	try("zero-seed", func() { zero.Seed(1) })
	try("zero-float64", func() { zero.Float64() })
	try("zero-read", func() {
		b := make([]byte, 4)
		zero.Read(b)
	})

	// A nil *Zipf is a different panic: the method checks its receiver.
	var z *rand.Zipf
	try("nil-zipf", func() { z.Uint64() })

	// NewZipf rejects parameters outside its domain by returning nil, and a
	// Zipf built over a nil source still panics inside the source.
	r := rand.New(rand.NewSource(1))
	fmt.Println("bad-s", rand.NewZipf(r, 1.0, 2.0, 10) == nil)
	fmt.Println("bad-v", rand.NewZipf(r, 1.5, 0.5, 10) == nil)
	fmt.Println("bad-s-hi", rand.NewZipf(r, 0.5, 2.0, 10) == nil)
	nilSrc := rand.NewZipf(nil, 1.5, 2.0, 10)
	try("zipf-nil-source", func() { nilSrc.Uint64() })

	// Range checks on the argument of the n variants.
	try("intn-zero", func() { rand.Intn(0) })
	try("intn-neg", func() { rand.Intn(-1) })
	try("int63n-zero", func() { rand.Int63n(0) })
	try("int31n-zero", func() { rand.Int31n(0) })
	try("int31n-neg", func() { rand.Int31n(-1) })

	try("perm-neg", func() { r.Perm(-1) })
	try("shuffle-neg", func() { r.Shuffle(-1, func(i, j int) {}) })

	// The boundary cases that do not panic.
	fmt.Println("intn-one", r.Intn(1))
	fmt.Println("int63n-one", r.Int63n(1))
	fmt.Println("int31n-one", r.Int31n(1))
	fmt.Println("perm-zero", len(r.Perm(0)))
	fmt.Println("shuffle-zero", func() bool {
		r.Shuffle(0, func(i, j int) {})
		return true
	}())

	// A nil Source behaves like the nil interface: calling through it panics.
	var s rand.Source
	try("nil-source", func() { s.Int63() })
	try("nil-source-seed", func() { s.Seed(3) })
}
