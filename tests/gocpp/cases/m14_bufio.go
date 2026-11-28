// contributor: zenobiatranoss
package main

import (
	"bufio"
	"fmt"
	"io"
	"os"
	"strings"
)

const dir = "goc_m14_bufio_tmp"

func show(label string, vals []string) {
	fmt.Print(label)
	for _, v := range vals {
		fmt.Printf("[%s]", v)
	}
	fmt.Println()
}

func scanWith(data string, split int) []string {
	f, err := os.Create(dir + "/scan.txt")
	if err != nil {
		return []string{"create-failed"}
	}
	f.WriteString(data)
	f.Close()

	in, err := os.Open(dir + "/scan.txt")
	if err != nil {
		return []string{"open-failed"}
	}
	defer in.Close()
	sc := bufio.NewScanner(in)
	if split == 0 {
		sc.Split(bufio.ScanWords)
	} else if split == 1 {
		sc.Split(bufio.ScanRunes)
	} else if split == 2 {
		sc.Split(bufio.ScanBytes)
	}
	var out []string
	for sc.Scan() {
		out = append(out, sc.Text())
	}
	if err := sc.Err(); err != nil {
		out = append(out, "ERR:"+err.Error())
	}
	return out
}

func main() {
	os.RemoveAll(dir)
	os.MkdirAll(dir, 0755)

	// line scanning drops the line ending, including a trailing carriage return
	f, _ := os.Create(dir + "/lines.txt")
	f.WriteString("alpha\nbeta\r\ngamma\nlast")
	f.Close()
	in, _ := os.Open(dir + "/lines.txt")
	sc := bufio.NewScanner(in)
	var lines []string
	for sc.Scan() {
		lines = append(lines, sc.Text())
	}
	show("lines:", lines)
	fmt.Println("scan err:", sc.Err())
	in.Close()

	show("words:", scanWith("one two\tthree\nfour\n", 0))
	show("words-unicode:", scanWith("one\u00a0two\u0085three four", 0))
	show("runes:", scanWith("héllo", 1))
	show("bytes:", scanWith("abc", 2))
	show("nonl:", scanWith("no newline at end", 3))

	// a token past the default 64 KiB limit fails with go's message
	big := strings.Repeat("x", 70000)
	bf, _ := os.Create(dir + "/big.txt")
	bf.WriteString(big)
	bf.Close()
	bin, _ := os.Open(dir + "/big.txt")
	bsc := bufio.NewScanner(bin)
	fmt.Println("big scan:", bsc.Scan(), "err:", bsc.Err())
	bin.Close()

	// reader: line, byte, unread, peek, buffered
	rf, _ := os.Create(dir + "/read.txt")
	rf.WriteString("alpha\nbeta\r\ngamma\nlast")
	rf.Close()
	rh, _ := os.Open(dir + "/read.txt")
	r := bufio.NewReader(rh)
	line, err := r.ReadString('\n')
	fmt.Printf("line=%q err=%v buffered=%d\n", line, err, r.Buffered())
	b, err := r.ReadByte()
	fmt.Printf("byte=%c err=%v\n", b, err)
	if uerr := r.UnreadByte(); uerr != nil {
		fmt.Println("unread:", uerr)
	}
	c, _ := r.ReadByte()
	fmt.Printf("again=%c buffered=%d\n", c, r.Buffered())
	rest, _ := r.ReadString('\n')
	fmt.Printf("rest=%q\n", rest)
	pk, _ := r.Peek(2)
	fmt.Printf("peek=%q buffered=%d\n", string(pk), r.Buffered())
	rb, _ := r.ReadBytes('\n')
	fmt.Printf("rbytes=%q\n", string(rb))
	rn, size, _ := r.ReadRune()
	fmt.Printf("rune=%c size=%d buffered=%d\n", rn, size, r.Buffered())
	raw := make([]byte, 3)
	n, _ := r.Read(raw)
	fmt.Printf("raw=%d %q buffered=%d\n", n, string(raw[:n]), r.Buffered())
	rl, prefix, _ := r.ReadLine()
	fmt.Printf("rline=%q prefix=%v\n", string(rl), prefix)
	rh.Close()

	// ReadSlice, Discard, and Size
	sf, _ := os.Create(dir + "/slice.txt")
	sf.WriteString("one\ntwo\nthree\n")
	sf.Close()
	sh, _ := os.Open(dir + "/slice.txt")
	sr := bufio.NewReader(sh)
	fmt.Println("size:", sr.Size())
	sl, serr := sr.ReadSlice('\n')
	fmt.Printf("slice=%q err=%v buffered=%d\n", string(sl), serr, sr.Buffered())
	dr, derr := sr.Discard(4)
	fmt.Printf("discard=%d err=%v buffered=%d\n", dr, derr, sr.Buffered())
	rem, _ := io.ReadAll(sr)
	fmt.Printf("rem=%q\n", string(rem))
	sh.Close()

	// sentinels are exported errors compared by identity
	lf, _ := os.Create(dir + "/long.txt")
	lf.WriteString(strings.Repeat("y", 5000) + "\n")
	lf.Close()
	lh, _ := os.Open(dir + "/long.txt")
	lr := bufio.NewReader(lh)
	part, perr := lr.ReadSlice('\n')
	fmt.Println("long slice:", len(part), perr == bufio.ErrBufferFull,
		"buffered:", lr.Buffered())
	lp, lperr := lr.Peek(4097)
	fmt.Println("long peek:", len(lp), lperr == bufio.ErrBufferFull)
	ll, prefix, lerr := lr.ReadLine()
	fmt.Println("long line:", len(ll), prefix, lerr)
	_, nerr := lr.Peek(-1)
	fmt.Println("negative:", nerr == bufio.ErrNegativeCount)
	fmt.Println("unread:", lr.UnreadRune() == bufio.ErrInvalidUnreadRune)
	lh.Close()

	// a reader over an empty file reports io.EOF with no data
	ef, _ := os.Create(dir + "/empty.txt")
	ef.Close()
	eh, _ := os.Open(dir + "/empty.txt")
	er := bufio.NewReader(eh)
	el, eerr := er.ReadString('\n')
	fmt.Printf("empty=%q eof=%v\n", el, eerr == io.EOF)
	eh.Close()

	// writer buffering, flush, and formatting through fmt
	wh, _ := os.Create(dir + "/write.txt")
	w := bufio.NewWriter(wh)
	fmt.Fprintf(w, "n=%d\n", 7)
	w.WriteString("tail")
	fmt.Println("buffered:", w.Buffered(), "available:", w.Available())
	if err := w.Flush(); err != nil {
		fmt.Println("flush:", err)
	}
	fmt.Println("after flush:", w.Buffered(), w.Available())
	wh.Close()
	got, _ := os.ReadFile(dir + "/write.txt")
	fmt.Printf("wrote=%q\n", string(got))

	// io helpers over concrete files and buffers
	os.WriteFile(dir+"/src.txt", []byte("payload-123"), 0644)
	si, _ := os.Open(dir + "/src.txt")
	do, _ := os.Create(dir + "/dst.txt")
	n2, err2 := io.Copy(do, si)
	fmt.Println("copy:", n2, err2)
	do.Close()
	si.Close()
	copied, _ := os.ReadFile(dir + "/dst.txt")
	fmt.Printf("copied=%q\n", string(copied))

	si2, _ := os.Open(dir + "/src.txt")
	do2, _ := os.Create(dir + "/dst2.txt")
	br := bufio.NewReader(si2)
	bw := bufio.NewWriter(do2)
	n3, err3 := io.Copy(bw, br)
	bw.Flush()
	fmt.Println("copy2:", n3, err3, "buffered:", bw.Buffered())
	do2.Close()
	si2.Close()
	copied2, _ := os.ReadFile(dir + "/dst2.txt")
	fmt.Printf("copied2=%q\n", string(copied2))

	si3, _ := os.Open(dir + "/src.txt")
	all, err4 := io.ReadAll(si3)
	fmt.Printf("readall=%q err=%v\n", string(all), err4)
	si3.Close()

	si4, _ := os.Open(dir + "/src.txt")
	br2 := bufio.NewReader(si4)
	head, _ := br2.Peek(4)
	fmt.Printf("peeked=%q\n", string(head))
	all2, _ := io.ReadAll(br2)
	fmt.Printf("readall2=%q buffered=%d\n", string(all2), br2.Buffered())
	si4.Close()

	do3, _ := os.Create(dir + "/dst3.txt")
	wsn, werr := io.WriteString(do3, "hello-writer")
	fmt.Println("writestring:", wsn, werr)
	do3.Close()
	copied3, _ := os.ReadFile(dir + "/dst3.txt")
	fmt.Printf("copied3=%q\n", string(copied3))

	// fmt.Fprint family against standard streams
	fmt.Fprintf(os.Stdout, "fmt:%s=%d\n", "x", 3)
	fmt.Fprintln(os.Stdout, "fprintln", 1, 2)
	fmt.Fprint(os.Stdout, "fprint", "-", 4, "\n")

	os.RemoveAll(dir)
}
