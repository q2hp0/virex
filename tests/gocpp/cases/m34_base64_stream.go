// contributor: zenobiatranoss
package main

import (
	"bytes"
	"encoding/base64"
	"fmt"
	"io"
)

func main() {
	// every preset encoding writes a stream with its own alphabet and padding.
	encs := []*base64.Encoding{
		base64.StdEncoding,
		base64.URLEncoding,
		base64.RawStdEncoding,
		base64.RawURLEncoding,
	}
	for i, enc := range encs {
		var sink bytes.Buffer
		w := base64.NewEncoder(enc, &sink)
		n, err := w.Write([]byte("abc"))
		fmt.Println(i, "w1", n, err, sink.String())
		n, err = w.Write([]byte("defgh"))
		fmt.Println(i, "w2", n, err, sink.String())
		fmt.Println(i, "close", w.Close(), sink.String())
		fmt.Println(i, "close again", w.Close())

		d := base64.NewDecoder(enc, bytes.NewBufferString(sink.String()))
		out, err := io.ReadAll(d)
		fmt.Println(i, "decode", string(out), err)
	}

	// padding depends only on the final quantum, not the write boundaries.
	var padded bytes.Buffer
	pw := base64.NewEncoder(base64.StdEncoding, &padded)
	for _, part := range []string{"a", "bc", "d", "ef"} {
		n, err := pw.Write([]byte(part))
		fmt.Println("chunk", part, n, err)
	}
	fmt.Println("padded close", pw.Close(), padded.String())

	var raw bytes.Buffer
	rw := base64.NewEncoder(base64.RawURLEncoding, &raw)
	rw.Write([]byte("a"))
	fmt.Println("raw one", rw.Close(), raw.String())
	raw.Reset()
	rw = base64.NewEncoder(base64.RawURLEncoding, &raw)
	rw.Write([]byte("ab"))
	fmt.Println("raw two", rw.Close(), raw.String())

	// a stream decoder reports corrupt input and unexpected EOF like Go.
	inputs := []string{
		"YWJjZGU=",
		"YWJjZg",
		"!!!!",
		"YWJj!ZGU=",
		"YWJj\nZGU=",
		"",
	}
	for i, text := range inputs {
		d := base64.NewDecoder(base64.StdEncoding, bytes.NewBufferString(text))
		out, err := io.ReadAll(d)
		fmt.Println("input", i, string(out), err)
	}

	// Read serves decoded bytes in several calls, then the error.
	d := base64.NewDecoder(base64.StdEncoding,
		bytes.NewBufferString("YWJjZg"))
	buf := make([]byte, 2)
	for i := 0; i < 4; i++ {
		n, err := d.Read(buf)
		fmt.Println("read", i, n, err, string(buf[:n]))
	}

	// the one-shot helpers still work next to the streaming API.
	text := base64.StdEncoding.EncodeToString([]byte("stream me"))
	back, err := base64.StdEncoding.DecodeString(text)
	fmt.Println("oneshot", text, string(back), err)

	// fmt and io.WriteString go through the encoder's Write method.
	var formatted bytes.Buffer
	fw := base64.NewEncoder(base64.StdEncoding, &formatted)
	fmt.Fprintf(fw, "%d-%s", 7, "z")
	io.WriteString(fw, "!")
	fmt.Println("formatted close", fw.Close(), formatted.String())
}
