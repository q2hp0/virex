// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
	"math"
	"math/rand"
	"strconv"
	"strings"
)

func main() {
	n, err := strconv.ParseInt("-0x1f", 0, 64)
	fmt.Println(n, err)
	u, err := strconv.ParseUint("0b1010", 0, 8)
	fmt.Println(u, err)
	fmt.Println(strconv.FormatUint(255, 16))
	b, err := strconv.ParseBool("TRUE")
	fmt.Println(b, err)
	f, err := strconv.ParseFloat("3.5", 64)
	fmt.Println(f, err)
	_, err = strconv.ParseInt("12x", 10, 64)
	fmt.Println(err)
	_, err = strconv.ParseInt("999", 10, 8)
	fmt.Println(err)
	fmt.Println(strconv.QuoteRune('x'))

	fmt.Println(strings.ContainsRune("hello", 'l'))
	fmt.Println(strings.IndexRune("héllo", 'l'))
	fmt.Println(strings.IndexByte("abc", 'c'))
	fmt.Println(strings.LastIndexByte("abcabc", 'b'))
	fmt.Println(strings.TrimPrefix("foobar", "foo"))
	fmt.Println(strings.TrimSuffix("foobar", "bar"))
	fmt.Println(strings.ContainsAny("hello", "xyz"))
	fmt.Println(strings.SplitAfter("a,b,c", ","))
	fmt.Println(strings.SplitAfterN("a,b,c", ",", 2))

	fmt.Println(math.Round(2.5), math.Round(-2.5))
	fmt.Println(math.Log10(1000), math.Log2(8), math.Cbrt(27))
	fmt.Println(math.Signbit(-3.0), math.Copysign(2, -0.0))
	fmt.Println(math.Dim(9, 4), math.Remainder(10, 3))

	parts := bytes.Split([]byte("a,b,c"), []byte(","))
	fmt.Println(parts)
	fmt.Println(string(bytes.Join(parts, []byte("-"))))
	fmt.Println(bytes.Fields([]byte("  a  b ")))
	fmt.Println(string(bytes.TrimSpace([]byte("  hi  "))))
	fmt.Println(bytes.Index([]byte("abc"), []byte("bc")))

	rand.Seed(7)
	p := rand.Perm(5)
	seen := make([]bool, 5)
	ok := true
	for _, v := range p {
		if v < 0 || v >= 5 || seen[v] {
			ok = false
		}
		seen[v] = true
	}
	fmt.Println(len(p), ok)
}
