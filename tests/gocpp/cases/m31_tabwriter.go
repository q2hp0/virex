// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
	"text/tabwriter"
)

func main() {
	fmt.Println(tabwriter.FilterHTML, tabwriter.StripEscape, tabwriter.AlignRight, tabwriter.DiscardEmptyColumns, tabwriter.TabIndent, tabwriter.Debug, tabwriter.Escape)

	var b bytes.Buffer
	w := tabwriter.NewWriter(&b, 0, 0, 1, ' ', tabwriter.AlignRight|tabwriter.Debug)
	fmt.Fprintln(w, "a\tb\tc\t")
	fmt.Fprintln(w, "aa\tbb\tcc\t")
	w.Flush()
	fmt.Print(b.String())

	var b2 bytes.Buffer
	w2 := tabwriter.NewWriter(&b2, 0, 0, 1, ' ', 0)
	fmt.Fprintln(w2, "a\tb\tc")
	fmt.Fprintln(w2, "aa\tbb\tcc")
	fmt.Fprintln(w2, "aaa\tbbbb\tc")
	w2.Flush()
	fmt.Print(b2.String())

	var b3 bytes.Buffer
	w3 := tabwriter.NewWriter(&b3, 0, 0, 1, ' ', tabwriter.FilterHTML|tabwriter.Debug)
	fmt.Fprintln(w3, "a\t<b>bb</b>\tc")
	fmt.Fprintln(w3, "aa\tbb\tcc")
	w3.Flush()
	fmt.Print(b3.String())
}
