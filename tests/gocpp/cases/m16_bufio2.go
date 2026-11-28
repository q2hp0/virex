// contributor: zenobiatranoss
package main

import (
	"bufio"
	"fmt"
	"os"
	"strings"
)

func main() {
	// writer size controls the flush threshold and Available.
	f, err := os.CreateTemp("", "bufio2*.txt")
	if err != nil {
		fmt.Println("create:", err)
		return
	}
	name := f.Name()
	w := bufio.NewWriterSize(f, 8)
	fmt.Println("wsize:", w.Size())
	fmt.Println("wavail0:", w.Available())
	w.WriteString("abc")
	fmt.Println("wbuf1:", w.Buffered(), "wavail1:", w.Available())
	w.WriteString("defgh")
	fmt.Println("wbuf2:", w.Buffered(), "wavail2:", w.Available())
	w.WriteString("ijkl")
	fmt.Println("wbuf3:", w.Buffered(), "wavail3:", w.Available())
	fmt.Println("flush:", w.Flush())
	f.Close()

	// a non-positive size means the default 4096.
	f2, _ := os.CreateTemp("", "bufio2b*.txt")
	w2 := bufio.NewWriterSize(f2, 0)
	fmt.Println("wsize2:", w2.Size(), "wavail2:", w2.Available())
	w2.Flush()
	f2.Close()
	os.Remove(f2.Name())

	// reader size clamps to 16 and Peek reports what is buffered.
	rf, err := os.Open(name)
	if err != nil {
		fmt.Println("open:", err)
		return
	}
	r := bufio.NewReaderSize(rf, 4)
	fmt.Println("rsize:", r.Size())
	p, perr := r.Peek(3)
	fmt.Println("peek:", string(p), perr, "buffered:", r.Buffered())
	s, serr := r.ReadString('\n')
	fmt.Println("line:", s, serr, "buffered:", r.Buffered())
	rf.Close()

	// ReadWriter forwards to the reader and the writer halves.
	rf2, _ := os.Open(name)
	wf2, _ := os.CreateTemp("", "bufio2c*.txt")
	rw := bufio.NewReadWriter(bufio.NewReader(rf2), bufio.NewWriter(wf2))
	fmt.Println("rwsizes:", rw.Reader.Size(), rw.Writer.Size())
	line, lerr := rw.ReadString('\n')
	fmt.Println("rwline:", line, lerr)
	n, nerr := rw.WriteString("written via rw\n")
	fmt.Println("rwwrite:", n, nerr, "rwbuf:", rw.Writer.Buffered())
	fmt.Println("rwflush:", rw.Flush())
	rw.Writer.WriteString("second\n")
	rw.Flush()
	wf2.Close()
	rf2.Close()

	back, _ := os.ReadFile(wf2.Name())
	fmt.Printf("rwfile:%q\n", string(back))
	os.Remove(wf2.Name())
	os.Remove(name)

	// ReadWriter over a strings.Reader is not allowed (needs *bufio.Reader),
	// so use a scanner over the same buffer through a temporary file instead.
	_ = strings.NewReader("")
}
