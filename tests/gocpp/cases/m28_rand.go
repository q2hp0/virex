// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math/rand"
)

func main() {
	// NewSource is the reproducible path: every value here must match Go
	// bit for bit, because the lagged fibonacci generator is ported exactly.
	r := rand.New(rand.NewSource(1))
	fmt.Println("int63", r.Int63(), r.Int63())
	fmt.Println("uint32", r.Uint32(), r.Uint32())
	fmt.Println("uint64", r.Uint64(), r.Uint64())
	fmt.Println("int31", r.Int31(), r.Int31())
	fmt.Println("int", r.Int(), r.Int())
	fmt.Println("int63n", r.Int63n(10), r.Int63n(1000000000000),
		r.Int63n(1024))
	fmt.Println("int31n", r.Int31n(10), r.Int31n(1000000), r.Int31n(256))
	fmt.Println("intn", r.Intn(10), r.Intn(1), r.Intn(1000000000))
	fmt.Println("float64", r.Float64(), r.Float64())
	fmt.Println("float32", r.Float32(), r.Float32())

	p := r.Perm(12)
	fmt.Println("perm", p)

	buf := make([]byte, 13)
	n, err := r.Read(buf)
	fmt.Println("read", n, err, buf)
	buf2 := make([]byte, 5)
	n, err = r.Read(buf2)
	fmt.Println("read2", n, err, buf2)

	fmt.Println("norm", r.NormFloat64(), r.NormFloat64())
	fmt.Println("exp", r.ExpFloat64(), r.ExpFloat64())

	r2 := rand.New(rand.NewSource(42))
	seen := make([]int, 9)
	for i := range seen {
		seen[i] = i
	}
	r2.Shuffle(len(seen), func(i, j int) {
		seen[i], seen[j] = seen[j], seen[i]
	})
	fmt.Println("shuffle", seen)

	// Seed resets the stream to the same state.
	r.Seed(1)
	fmt.Println("reseed", r.Int63(), r.Int63())

	// A source is usable on its own, through the interface and through
	// Source64, and Seed restarts it.
	src := rand.NewSource(7)
	var s rand.Source = src
	fmt.Println("source", s.Int63(), s.Int63())
	s.Seed(9)
	fmt.Println("source2", s.Int63())
	fmt.Println("source-uint64", rand.New(rand.NewSource(3)).Uint64())

	// Special seeds: zero is remapped, and negative seeds wrap.
	for _, seed := range []int64{0, -1, -2147483648, 2147483647, 89482311} {
		z := rand.New(rand.NewSource(seed))
		fmt.Println("seed", seed, z.Int63(), z.Int63())
	}

	// Zipf variates share the generator, so the stream continues.
	zr := rand.New(rand.NewSource(5))
	z := rand.NewZipf(zr, 1.5, 2.0, 100)
	fmt.Println("zipf", z.Uint64(), z.Uint64(), z.Uint64())
	if bad := rand.NewZipf(zr, 1.0, 2.0, 100); bad == nil {
		fmt.Println("zipf-bad nil")
	}
	if bad := rand.NewZipf(zr, 2.0, 0.5, 100); bad == nil {
		fmt.Println("zipf-v nil")
	}
	fmt.Println("zipf-after", z.Uint64())

	// The package level helpers are a separate generator. They are not bit
	// compatible with Go 1.24 (which seeds from the runtime), but Seed makes
	// them reproducible and Perm must still be a permutation.
	rand.Seed(1)
	a := rand.Perm(8)
	fmt.Println("pkgperm-len", len(a))
	sorted := true
	for i := 0; i < len(a); i++ {
		for j := i + 1; j < len(a); j++ {
			if a[i] == a[j] {
				sorted = false
			}
		}
	}
	fmt.Println("pkgperm-unique", sorted)
	fmt.Println("pkgintn", rand.Intn(5) >= 0 && rand.Intn(5) < 5)
	fmt.Println("pkgfloat", rand.Float64() >= 0 && rand.Float64() < 1)
}
