// contributor: zenobiatranoss
package main

import (
	"fmt"
	"math"
	"strconv"
)

func main() {
	vals := []float64{1.5, 0, 1234567.891, 0.000012345, 1e20, 1e21,
		1e-7, math.Pi, 1.0 / 3.0, -1.25, math.MaxFloat64,
		math.SmallestNonzeroFloat64}
	for _, v := range vals {
		fmt.Printf("%s|%s|%s|%s|%s\n",
			strconv.FormatFloat(v, 'f', -1, 64),
			strconv.FormatFloat(v, 'e', -1, 64),
			strconv.FormatFloat(v, 'g', -1, 64),
			strconv.FormatFloat(v, 'f', 3, 64),
			strconv.FormatFloat(v, 'g', 4, 64))
	}
	fmt.Println(strconv.FormatFloat(float64(float32(0.1)), 'g', -1, 32))
	fmt.Println(strconv.FormatFloat(float64(float32(1.0/3.0)), 'f', -1, 32))
	fmt.Println(strconv.FormatFloat(math.Inf(1), 'f', 2, 64),
		strconv.FormatFloat(math.Inf(-1), 'e', 2, 64),
		strconv.FormatFloat(math.NaN(), 'g', 2, 64))
	nz := math.Copysign(0, -1)
	fmt.Println(strconv.FormatFloat(nz, 'f', -1, 64),
		strconv.FormatFloat(nz, 'e', -1, 64),
		strconv.FormatFloat(nz, 'f', 2, 64))

	for _, s := range []string{`"hello"`, `"a\nb\t\u00e9"`, `"\x41\101"`,
		`'a'`, "'\\n'", "`raw\\n`", `"bad`, `"\q"`, `""`, `"\xff"`,
		`"\uD800"`, `"\400"`, `'ab'`, "`a\rb`", `"\U0001F600"`} {
		u, err := strconv.Unquote(s)
		fmt.Printf("unquote %s -> %q %v\n", s, u, err)
	}

	for _, s := range []string{"abc", "a`b", "a\tb", "a\nb", "héllo",
		"\ufeffx"} {
		fmt.Println("backquote", strconv.CanBackquote(s))
	}
	fmt.Println(strconv.QuoteToASCII("héllo\x7f\n"))
	fmt.Println(strconv.QuoteRuneToASCII('é'), strconv.QuoteRuneToASCII(0x1F600),
		strconv.QuoteRune('\x7f'))
	fmt.Println(strconv.IsPrint('a'), strconv.IsPrint(0xa0),
		strconv.IsPrint('é'), strconv.IsGraphic(0xa0), strconv.IsPrint(0x7f),
		strconv.IsPrint(0x2028), strconv.IsGraphic(0x2028))

	b := []byte("x=")
	b = strconv.AppendInt(b, -42, 10)
	b = strconv.AppendUint(b, 255, 16)
	b = strconv.AppendBool(b, true)
	b = strconv.AppendFloat(b, 3.25, 'f', 2, 64)
	b = strconv.AppendQuote(b, "hi\n")
	b = strconv.AppendQuoteRune(b, 'é')
	b = strconv.AppendQuoteToASCII(b, "é")
	b = strconv.AppendQuoteRuneToASCII(b, 'é')
	fmt.Printf("%s\n", b)

	for _, s := range []string{"", `"a"`, `"a\`, `'a'`, "`x`", "x"} {
		p, err := strconv.QuotedPrefix(s)
		fmt.Printf("prefix %q %v\n", p, err)
	}
}
