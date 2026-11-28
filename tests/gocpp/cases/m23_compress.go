// contributor: zenobiatranoss
package main

import (
	"bytes"
	"compress/flate"
	"compress/gzip"
	"compress/zlib"
	"encoding/hex"
	"fmt"
	"io"
	"strings"
)

func main() {
	// a zlib stream produced by go with dynamic huffman codes.
	blob, _ := hex.DecodeString("789c2ac94855282ccd4cce56482aca2fcf5348cbaf50c82acd2d2856c82f4b2d520049e72456552aa4e4a7eb298c2a1e553caa7854f1a8e251c5c34c31200000ffff8d988b37")
	zr, err := zlib.NewReader(bytes.NewReader(blob))
	fmt.Println("zlib blob new", err)
	data, err := io.ReadAll(zr)
	fmt.Println("zlib blob", len(data), err)
	fmt.Println(string(data[:26]))
	fmt.Println(string(data[len(data)-12:]))
	fmt.Println("zlib close", zr.Close())

	// flipping the adler32 trailer must be reported on read, not on open.
	bad := make([]byte, len(blob))
	copy(bad, blob)
	bad[len(bad)-1] = bad[len(bad)-1] ^ 0xff
	zr2, err := zlib.NewReader(bytes.NewReader(bad))
	fmt.Println("badsum new", err)
	_, err = io.ReadAll(zr2)
	fmt.Println("badsum read", err)

	_, err = zlib.NewReader(bytes.NewReader([]byte{1, 2, 3}))
	fmt.Println("badhdr zlib", err)
	_, err = gzip.NewReader(bytes.NewReader([]byte{1, 2, 3}))
	fmt.Println("badhdr gzip", err)

	// round trip through our own writers.
	text := strings.Repeat("compress me! ", 40)
	var b bytes.Buffer
	zw := zlib.NewWriter(&b)
	n, err := zw.Write([]byte(text))
	fmt.Println("zw write", n, err)
	fmt.Println("zw flush", zw.Flush())
	fmt.Println("zw close", zw.Close())
	_, werr := zw.Write([]byte("x"))
	fmt.Println("zw after close", werr)
	fmt.Println("zw close again", zw.Close())

	zr3, err := zlib.NewReader(&b)
	fmt.Println("zr3 new", err)
	got, err := io.ReadAll(zr3)
	fmt.Println("zr3 read", len(got), string(got) == text, err)

	// flate with a flush in the middle of the stream.
	var fb bytes.Buffer
	fw, err := flate.NewWriter(&fb, flate.BestSpeed)
	fmt.Println("fw new", err)
	fw.Write([]byte("first half|"))
	fw.Flush()
	fw.Write([]byte("second half"))
	fw.Close()
	fr := flate.NewReader(&fb)
	fout, err := io.ReadAll(fr)
	fmt.Println("flate read", string(fout), err)

	// a truncated stored block is an unexpected EOF.
	fr2 := flate.NewReader(bytes.NewReader([]byte{0x01, 0x05, 0x00, 0xfa, 0xff, 'a'}))
	_, err = io.ReadAll(fr2)
	fmt.Println("truncated", err)

	// corrupt huffman data. go embeds a bit offset in the text, so only the
	// fact that decoding failed is compared.
	fr3 := flate.NewReader(bytes.NewReader([]byte{0x07, 0xff, 0xff, 0xff, 0xff, 0xff}))
	_, err = io.ReadAll(fr3)
	fmt.Println("corrupt", err != nil)

	// two gzip members concatenated into one stream.
	gz, _ := hex.DecodeString("1f8b08180000000000ff6e0063004acb2c2a2e51c84dcd4d4a2de202040000ffffa7f4850a0d0000001f8b08000000000000ff2a4e4dcecf4b51c84dcd4d4a2de202040000ffff36184b0e0e000000")
	gr, err := gzip.NewReader(bytes.NewReader(gz))
	fmt.Println("gr new", err)
	all, err := io.ReadAll(gr)
	fmt.Println("gr all", len(all), err)
	fmt.Printf("%q\n", string(all))

	gr2, _ := gzip.NewReader(bytes.NewReader(gz))
	gr2.Multistream(false)
	one, err := io.ReadAll(gr2)
	fmt.Println("gr one", len(one), err)
	fmt.Printf("%q\n", string(one))

	// gzip writer fed through io.Copy.
	var gb bytes.Buffer
	gw := gzip.NewWriter(&gb)
	copied, err := io.Copy(gw, strings.NewReader(text))
	fmt.Println("gz copy", copied, err)
	fmt.Println("gz close", gw.Close())
	gr3, err := gzip.NewReader(&gb)
	fmt.Println("gr3 new", err)
	back, err := io.ReadAll(gr3)
	fmt.Println("gr3 read", len(back), string(back) == text, err)

	// a zlib writer can be reused on a fresh sink.
	var b2 bytes.Buffer
	zw2 := zlib.NewWriter(&b2)
	zw2.Write([]byte("old"))
	zw2.Close()
	var b3 bytes.Buffer
	zw2.Reset(&b3)
	zw2.Write([]byte("new"))
	zw2.Close()
	zr4, _ := zlib.NewReader(&b3)
	r4, _ := io.ReadAll(zr4)
	fmt.Println("zlib reset", string(r4))
}
