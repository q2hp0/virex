// contributor: zenobiatranoss
package main

import (
	"bufio"
	"bytes"
	"fmt"
	"io"
	"os"
)

const dir = "goc_m15_buffers_tmp"

func fill(b *bytes.Buffer) {
	b.WriteString("ptr,")
}

func main() {
	os.RemoveAll(dir)
	os.MkdirAll(dir, 0755)

	// bytes.Buffer writes and reads through the unread window.
	var bb bytes.Buffer
	bb.WriteString("alpha,")
	bb.Write([]byte("beta,"))
	bb.WriteByte('g')
	bb.WriteRune('δ')
	fmt.Println("buffer:", bb.String(), bb.Len())
	line, lerr := bb.ReadString(',')
	fmt.Println("readstring:", line, lerr, "remaining:", bb.String())
	nxt := bb.Next(2)
	fmt.Println("next:", string(nxt), "remaining:", bb.String())
	bb.Truncate(1)
	fmt.Println("truncated:", bb.String())

	// reading to empty keeps UnreadByte working, as in go.
	ub := bytes.NewBufferString("Q")
	c, _ := ub.ReadByte()
	fmt.Println("read:", string(c), "unread:", ub.UnreadByte(), "again:", ub.String())
	ub.ReadByte()
	fmt.Println("bad unread after reset:", ub.Len(), ub.UnreadByte())

	// a pointer receiver through a helper function.
	bp := bytes.NewBufferString("x")
	fill(bp)
	fmt.Fprintf(bp, "n=%d", 3)
	fmt.Println("ptr buffer:", bp.String())

	// bytes.Reader: reads, size, seek from the end, and read-at.
	br := bytes.NewReader([]byte("abcdef"))
	one := make([]byte, 2)
	br.Read(one)
	fmt.Println("bytes reader:", string(one), br.Len(), br.Size())
	br.Seek(-1, io.SeekEnd)
	tail, _ := br.ReadByte()
	fmt.Println("tail:", string(tail))
	br.Seek(0, io.SeekStart)
	at := make([]byte, 4)
	an, aerr := br.ReadAt(at, 1)
	fmt.Printf("readat=%d %q err=%v\n", an, string(at), aerr)

	// WriteTo a buffered writer.
	os.WriteFile(dir+"/in.txt", []byte("alpha\nbeta\ngamma\n"), 0644)
	wsrc := bytes.NewReader([]byte("buffer to file"))
	f2, _ := os.Create(dir + "/out2.txt")
	bw := bufio.NewWriter(f2)
	bn, berr := wsrc.WriteTo(bw)
	bw.Flush()
	f2.Close()
	fmt.Println("reader writeto:", bn, berr)
	got2, _ := os.ReadFile(dir + "/out2.txt")
	fmt.Printf("out2=%q\n", string(got2))

	// io.Copy file -> bytes.Buffer and io.ReadAll from a buffer.
	ff, _ := os.Open(dir + "/in.txt")
	dst := bytes.NewBuffer(nil)
	cn, _ := io.Copy(dst, ff)
	ff.Close()
	fmt.Println("copy to buffer:", cn, dst.Len())
	fmt.Printf("copied=%q\n", dst.String())

	dst2 := bytes.NewBufferString("rest")
	all, _ := io.ReadAll(dst2)
	fmt.Printf("readall=%q left=%d\n", string(all), dst2.Len())

	// ReadString over a delimiter loop, ending in EOF.
	parts := bytes.NewBufferString("a,b,c")
	for {
		p, err := parts.ReadString(',')
		if p != "" {
			fmt.Printf("part=%q ", p)
		}
		if err != nil {
			fmt.Println("err:", err)
			break
		}
	}

	// writes after a partial read compact the consumed prefix.
	parts.WriteString("xyz")
	fmt.Println("after:", parts.String(), parts.Len())
	fmt.Println("next:", string(parts.Next(2)), "left:", parts.String())
	parts.Reset()
	fmt.Println("reset:", parts.Len(), parts.String() == "")

	// Title upper-cases word starts; ToTitle upper-cases every letter.
	fmt.Println(string(bytes.Title([]byte("hello world"))))
	fmt.Println(string(bytes.ToTitle([]byte("hello world"))))

	// ReadBytes returns bytes and keeps its delimiter.
	rb := bytes.NewBufferString("k1|k2|")
	bpart, _ := rb.ReadBytes('|')
	fmt.Printf("readbytes=%q left=%q\n", string(bpart), rb.String())

	// Grow, Available, and Truncate panics are not exercised here.
	var g bytes.Buffer
	g.Grow(8)
	g.WriteString("abc")
	fmt.Println("available:", g.Available() >= 0, "len:", g.Len())

	// fmt.Fprint family and io.WriteString accept a Buffer.
	var fb bytes.Buffer
	fmt.Fprintf(&fb, "n=%d", 4)
	fmt.Fprintln(&fb, "!")
	fmt.Println("fmt buffer:", fb.String())
	var wb bytes.Buffer
	wsn, _ := io.WriteString(&wb, "io-write")
	fmt.Println("writestring:", wsn, wb.String())

	// io.Copy from a strings.Reader into a Buffer.
	src := bytes.NewBufferString("")
	_ = src
	var cb bytes.Buffer
	cn2, _ := io.Copy(&cb, bytes.NewReader([]byte("into buffer")))
	fmt.Println("copy bytes:", cn2, cb.String())

	os.RemoveAll(dir)
}
