// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math"
	"math/rand/v2"
)

func bits64(f float64) uint64 { return math.Float64bits(f) }

func bits32(f float32) uint32 { return math.Float32bits(f) }

func main() {
	// the PCG-DXSM stream is fully determined by its seed.
	p := rand.NewPCG(1, 2)
	for i := 0; i < 10; i++ {
		fmt.Printf("pcg %d\n", p.Uint64())
	}
	p.Seed(42, 99)
	for i := 0; i < 5; i++ {
		fmt.Printf("pcg2 %d\n", p.Uint64())
	}

	r := rand.New(rand.NewPCG(7, 11))
	for i := 0; i < 3; i++ {
		fmt.Printf("i64 %d u32 %d i32 %d i %d u %d\n",
			r.Int64(), r.Uint32(), r.Int32(), r.Int(), r.Uint())
	}
	for i := 0; i < 5; i++ {
		fmt.Printf("n %d %d %d %d %d %d\n", r.Int64N(1000),
			r.Uint64N(1000), r.Int32N(1000), r.Uint32N(1000),
			r.IntN(1000), r.UintN(1000))
	}
	for i := 0; i < 5; i++ {
		fmt.Printf("f %d %d\n", bits64(r.Float64()), bits32(r.Float32()))
	}
	fmt.Printf("perm %v\n", r.Perm(10))
	xs := []int{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}
	r.Shuffle(len(xs), func(i, j int) { xs[i], xs[j] = xs[j], xs[i] })
	fmt.Printf("shuf %v\n", xs)

	n := rand.New(rand.NewPCG(123, 456))
	for i := 0; i < 6; i++ {
		fmt.Printf("norm %d exp %d\n", bits64(n.NormFloat64()),
			bits64(n.ExpFloat64()))
	}

	z := rand.NewZipf(rand.New(rand.NewPCG(5, 6)), 2.5, 1.5, 1000)
	for i := 0; i < 8; i++ {
		fmt.Printf("zipf %d\n", z.Uint64())
	}

	var seed [32]byte
	for i := range seed {
		seed[i] = byte(i)
	}
	c := rand.NewChaCha8(seed)
	for i := 0; i < 10; i++ {
		fmt.Printf("cc %d\n", c.Uint64())
	}
	c.Seed(seed)
	buf := make([]byte, 3)
	c.Read(buf)
	fmt.Printf("read %x\n", buf)
	buf = make([]byte, 8)
	c.Read(buf)
	fmt.Printf("read %x\n", buf)
	buf = make([]byte, 13)
	c.Read(buf)
	fmt.Printf("read %x\n", buf)
	buf = make([]byte, 2)
	c.Read(buf)
	fmt.Printf("read %x\n", buf)

	cr := rand.New(rand.NewChaCha8(seed))
	for i := 0; i < 4; i++ {
		fmt.Printf("cr %d %d\n", cr.Uint64(), cr.Int64N(77))
	}

	// the package level generator is seeded from the runtime in go, so only
	// its documented ranges are comparable.
	fmt.Println(rand.Int64() >= 0)
	fmt.Println(rand.Int32() >= 0)
	fmt.Println(rand.Int() >= 0)
	v := rand.Int64N(100)
	fmt.Println(v >= 0 && v < 100)
	w := rand.Uint64N(100)
	fmt.Println(w < 100)
	x := rand.Int32N(100)
	fmt.Println(x >= 0 && x < 100)
	y := rand.Uint32N(100)
	fmt.Println(y < 100)
	q := rand.IntN(100)
	fmt.Println(q >= 0 && q < 100)
	u := rand.UintN(100)
	fmt.Println(u < 100)
	f := rand.Float64()
	fmt.Println(f >= 0 && f < 1)
	g := rand.Float32()
	fmt.Println(g >= 0 && g < 1)
	fmt.Println(len(rand.Perm(5)))
	ys := []int{0, 1, 2, 3, 4}
	rand.Shuffle(len(ys), func(i, j int) { ys[i], ys[j] = ys[j], ys[i] })
	fmt.Println(len(ys))
}
