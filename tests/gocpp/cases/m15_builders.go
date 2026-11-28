// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
	"io"
	"os"
	"strings"
)

const dir = "goc_m15_builders_tmp"

func fillBuilder(b *strings.Builder) {
	b.WriteString("ptr,")
}

func main() {
	os.RemoveAll(dir)
	os.MkdirAll(dir, 0755)

	// strings.Builder: byte, rune, and string writes plus counts.
	var b strings.Builder
	n, _ := b.WriteString("hello")
	b.WriteByte(' ')
	b.WriteRune('و')
	b.WriteString("orld")
	fmt.Println("builder:", b.String(), b.Len(), n)

	b.Reset()
	b.Grow(16)
	fmt.Fprintln(&b, "line")
	fmt.Println("after reset:", b.String(), b.Len())

	var pb strings.Builder
	fillBuilder(&pb)
	fmt.Fprintln(&pb, "tail")
	fmt.Println("ptr builder:", pb.String())

	// strings.Reader: reads, unread, rune decoding, seek, and size.
	r := strings.NewReader("héllo, world")
	buf := make([]byte, 4)
	k, err := r.Read(buf)
	fmt.Println("read:", k, string(buf[:k]), err)
	c, _ := r.ReadByte()
	fmt.Println("byte:", string(c), "len:", r.Len(), "size:", r.Size())
	if uerr := r.UnreadByte(); uerr != nil {
		fmt.Println("unread byte:", uerr)
	}
	ch, size, _ := r.ReadRune()
	fmt.Println("rune:", string(ch), size)
	pos, _ := r.Seek(0, io.SeekStart)
	fmt.Println("seek:", pos)
	all, _ := io.ReadAll(r)
	fmt.Println("rest:", string(all))

	// ReadAt does not move the cursor.
	ra := strings.NewReader("abcdef")
	part := make([]byte, 3)
	rn, rerr := ra.ReadAt(part, 2)
	fmt.Printf("readat=%d %q err=%v len=%d\n", rn, string(part), rerr, ra.Len())

	// strings.Replacer: first matching pair wins, no overlaps.
	rep := strings.NewReplacer("a", "1", "bb", "22")
	fmt.Println("replacer:", rep.Replace("abbaa"))

	var sb strings.Builder
	tr := strings.NewReplacer("x", "y")
	if _, werr := tr.WriteString(&sb, "x-x"); werr != nil {
		fmt.Println("replacer write:", werr)
	}
	fmt.Println("replacer write:", sb.String())

	// NewReplacer with no arguments copies its input unchanged.
	empty := strings.NewReplacer()
	fmt.Println("empty replacer:", empty.Replace("keep"))

	// the extra string helpers added with the containers.
	fmt.Println("indexany:", strings.IndexAny("héllo", "lz"),
		strings.LastIndexAny("héllo", "l"),
		strings.LastIndexFunc("a1b2", func(r rune) bool {
			return r >= '0' && r <= '9'
		}))
	fmt.Println("trimfunc:", strings.TrimFunc("xxhixx", func(r rune) bool {
		return r == 'x'
	}))
	fmt.Println("trimleft:", strings.TrimLeftFunc("yyhi", func(r rune) bool {
		return r == 'y'
	}))
	fmt.Println("trimright:", strings.TrimRightFunc("hiyy", func(r rune) bool {
		return r == 'y'
	}))
	fmt.Println("valid:", strings.ToValidUTF8("ok\xff\xfebad", "?"))
	fmt.Println("clone:", strings.Clone("same"))
	fmt.Println("title:", strings.Title("hello world"),
		strings.ToTitle("hello world"))

	// WriteTo dispatches on the sink: a file here.
	src := strings.NewReader("write me")
	f, _ := os.Create(dir + "/out1.txt")
	wn, werr := src.WriteTo(f)
	f.Close()
	fmt.Println("writeto:", wn, werr)
	got, _ := os.ReadFile(dir + "/out1.txt")
	fmt.Printf("out1=%q\n", string(got))

	// fmt.Fprint family also accepts an in-memory writer.
	var fb strings.Builder
	fmt.Fprintf(&fb, "n=%d", 3)
	fmt.Fprintln(&fb, "!")
	fmt.Println("fmt builder:", fb.String())

	// io.Copy from a file into a strings.Builder.
	os.WriteFile(dir+"/in.txt", []byte("copied file"), 0644)
	fh, _ := os.Open(dir + "/in.txt")
	var cb strings.Builder
	cn, cerr := io.Copy(&cb, fh)
	fh.Close()
	fmt.Println("copy:", cn, cerr, cb.String())

	// io.WriteString accepts a Builder.
	var wb strings.Builder
	wsn, _ := io.WriteString(&wb, "io-write")
	fmt.Println("writestring:", wsn, wb.String())

	// a bytes.Buffer can feed a strings.Reader-style copy loop too.
	src2 := bytes.NewReader([]byte("from bytes"))
	var cb2 strings.Builder
	cn2, _ := io.Copy(&cb2, src2)
	fmt.Println("copy bytes:", cn2, cb2.String())

	os.RemoveAll(dir)
}
