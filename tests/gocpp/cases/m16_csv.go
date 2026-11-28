// contributor: zenobiatranoss
package main

import (
	"encoding/csv"
	"fmt"
	"os"
	"strings"
)

func show(rec []string) {
	fmt.Print("[")
	for i, f := range rec {
		if i > 0 {
			fmt.Print(" ")
		}
		fmt.Printf("%q", f)
	}
	fmt.Print("]")
}

func main() {
	data := "name,age,city\n" +
		"alice,30,\"New York\"\n" +
		"bob,25,\"a,b\"\n" +
		"carol,41,\"line\nbreak\"\n" +
		"dave,19,\"say \"\"hi\"\"\"\n"

	r := csv.NewReader(strings.NewReader(data))
	records, err := r.ReadAll()
	if err != nil {
		fmt.Println("readall err:", err)
		return
	}
	fmt.Println("records:", len(records))
	for i, rec := range records {
		fmt.Printf("%d: ", i)
		show(rec)
		fmt.Printf(" (%d fields)\n", len(rec))
	}

	// one record at a time, and the field positions.
	r2 := csv.NewReader(strings.NewReader("a,b\nc,d\n"))
	for {
		rec, err := r2.Read()
		if err != nil {
			fmt.Println("done:", err)
			break
		}
		line, col := r2.FieldPos(0)
		fmt.Printf("%v at %d:%d offset=%d\n", rec, line, col,
			r2.InputOffset())
	}

	// custom delimiter, comment, and lazy quotes.
	r3 := csv.NewReader(strings.NewReader("# skip\na|b\n\"x\"|y\n"))
	r3.Comma = '|'
	r3.Comment = '#'
	rec3, err3 := r3.ReadAll()
	fmt.Println("custom:", rec3, err3)

	// a bare quote is rejected unless LazyQuotes is set.
	r4 := csv.NewReader(strings.NewReader("a\"b,c\n"))
	_, err4 := r4.Read()
	fmt.Println("bare:", err4)

	r5 := csv.NewReader(strings.NewReader("a\"b,c\n"))
	r5.LazyQuotes = true
	rec5, err5 := r5.Read()
	fmt.Println("lazy:", rec5, err5)

	// field count mismatch.
	r6 := csv.NewReader(strings.NewReader("a,b\nc\n"))
	r6.FieldsPerRecord = 2
	_, err6 := r6.Read()
	fmt.Println("count1:", err6)
	_, err7 := r6.Read()
	fmt.Println("count2:", err7)

	// write side.
	var sb strings.Builder
	w := csv.NewWriter(&sb)
	rows := [][]string{
		{"name", "note"},
		{"x", "has,comma"},
		{"y", "has \"quote\""},
		{"z", "has\nnewline"},
		{"", " leading space"},
		{"plain", ""},
	}
	if err := w.WriteAll(rows); err != nil {
		fmt.Println("write err:", err)
	}
	w.Flush()
	fmt.Printf("csvout:\n%s", sb.String())

	// CRLF mode and a direct Write.
	var sb2 strings.Builder
	w2 := csv.NewWriter(&sb2)
	w2.UseCRLF = true
	w2.Write([]string{"a", "b"})
	w2.Write([]string{"c", "d"})
	w2.Flush()
	fmt.Printf("crlf:%q\n", sb2.String())
	fmt.Println("werr:", w2.Error())

	// write to a real file, then read it back.
	f, ferr := os.CreateTemp("", "csvprobe*.csv")
	if ferr != nil {
		fmt.Println("temp err:", ferr)
		return
	}
	defer os.Remove(f.Name())
	wf := csv.NewWriter(f)
	wf.WriteAll(rows)
	wf.Flush()
	f.Close()

	rf, rerr := os.Open(f.Name())
	if rerr != nil {
		fmt.Println("open err:", rerr)
		return
	}
	defer rf.Close()
	rr := csv.NewReader(rf)
	back, berr := rr.ReadAll()
	fmt.Println("roundtrip:", len(back), berr)
	for _, rec := range back {
		fmt.Print("  ")
		show(rec)
		fmt.Println()
	}
}
