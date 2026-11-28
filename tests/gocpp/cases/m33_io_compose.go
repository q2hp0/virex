// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
	"io"
	"strings"
)

func main() {
	// MultiWriter fans one write out to every sink.
	var a, b bytes.Buffer
	mw := io.MultiWriter(&a, &b)
	n, err := mw.Write([]byte("hello"))
	fmt.Println(n, err)
	n, err = mw.Write([]byte(" world"))
	fmt.Println(n, err)
	fmt.Println(a.String())
	fmt.Println(b.String())

	// an empty MultiWriter accepts the write and reports the full length.
	empty := io.MultiWriter()
	n, err = empty.Write([]byte("abc"))
	fmt.Println("empty multiwriter", n, err)

	// TeeReader copies what it reads into a sink.
	var t bytes.Buffer
	tr := io.TeeReader(strings.NewReader("abcdef"), &t)
	buf := make([]byte, 3)
	n, err = tr.Read(buf)
	fmt.Println(n, err, string(buf[:n]))
	n, err = tr.Read(buf)
	fmt.Println(n, err, string(buf[:n]))
	fmt.Println(t.String())
	rest, err := io.ReadAll(tr)
	fmt.Println(string(rest), err)
	fmt.Println(t.String())

	// LimitReader stops at n bytes and reports EOF afterwards.
	lr := io.LimitReader(strings.NewReader("0123456789"), 4)
	data, err := io.ReadAll(lr)
	fmt.Println(string(data), err)
	buf = make([]byte, 10)
	n, err = lr.Read(buf)
	fmt.Println(n, err)

	lr = io.LimitReader(strings.NewReader("abcdef"), 0)
	n, err = lr.Read(buf)
	fmt.Println("zero limit", n, err)

	lr = io.LimitReader(strings.NewReader("abcdef"), -3)
	data, err = io.ReadAll(lr)
	fmt.Println("negative limit", len(data), err)

	// MultiReader concatenates sources and skips exhausted ones.
	mr := io.MultiReader(strings.NewReader("ab"), strings.NewReader("cd"),
		strings.NewReader(""))
	data, err = io.ReadAll(mr)
	fmt.Println(string(data), err)

	mr = io.MultiReader()
	data, err = io.ReadAll(mr)
	fmt.Println("empty multireader", len(data), err)

	mr = io.MultiReader(strings.NewReader(""), strings.NewReader("x"),
		strings.NewReader(""), strings.NewReader("y"))
	data, err = io.ReadAll(mr)
	fmt.Println(string(data), err)

	// NopCloser reads through and its Close does nothing.
	nc := io.NopCloser(strings.NewReader("xyz"))
	data, err = io.ReadAll(nc)
	fmt.Println(string(data), err)
	fmt.Println(nc.Close())

	// fmt printing to a fan-out writer.
	var c, d bytes.Buffer
	fw := io.MultiWriter(&c, &d)
	fmt.Fprintf(fw, "%d-%s", 7, "z")
	fmt.Fprintln(fw, "!")
	fmt.Println(c.String(), d.String())

	// io.WriteString to a fan-out writer.
	var e, f bytes.Buffer
	sw := io.MultiWriter(&e, &f)
	cnt, err := io.WriteString(sw, "hi")
	fmt.Println(cnt, err, e.String(), f.String())

	// io.Copy through a limit reader and a tee.
	var out, sink bytes.Buffer
	tee := io.TeeReader(io.LimitReader(strings.NewReader("0123456789"), 5),
		&sink)
	cnt64, err := io.Copy(&out, tee)
	fmt.Println(cnt64, err, out.String(), sink.String())

	// io.ReadFull across a concatenated source.
	src := io.MultiReader(strings.NewReader("abc"), strings.NewReader("def"))
	small := make([]byte, 2)
	n, err = io.ReadFull(src, small)
	fmt.Println(n, err, string(small))
	n, err = io.ReadFull(src, small)
	fmt.Println(n, err, string(small))
	n, err = io.ReadFull(src, small)
	fmt.Println(n, err, string(small))

	// io.CopyN from a limit reader.
	var part bytes.Buffer
	lim := io.LimitReader(strings.NewReader("abcdefgh"), 6)
	cnt64, err = io.CopyN(&part, lim, 4)
	fmt.Println(cnt64, err, part.String())
}
