// contributor: zenobiatranoss
package main

import (
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"maps"
	"os"
	"sort"
)

func main() {
	// maps: clone, copy, equality, delete by predicate, and clear.
	m := map[string]int{"a": 1, "b": 2, "c": 3}
	c := maps.Clone(m)
	fmt.Println("clone:", c, maps.Equal(m, c))
	c["d"] = 4
	fmt.Println("after clone write:", m, c)

	dst := map[string]int{"x": 9}
	maps.Copy(dst, m)
	fmt.Println("copy:", dst)

	var nilMap map[string]int
	empty := map[string]int{}
	fmt.Println("nil equal:", maps.Equal(nilMap, nilMap),
		maps.Equal(nilMap, empty), maps.Equal(empty, nilMap))
	fmt.Println("nil clone:", maps.Clone(nilMap) == nil)

	fmt.Println("equal diff:", maps.Equal(map[int]string{1: "a"}, map[int]string{1: "b"}))
	fmt.Println("equalfunc:", maps.EqualFunc(map[string]int{"a": 1},
		map[string]int{"a": 2}, func(v1, v2 int) bool { return v1 == 1 }))

	words := map[string]int{"one": 1, "two": 2, "three": 3, "four": 4}
	maps.DeleteFunc(words, func(k string, v int) bool { return len(k) == 3 })
	fmt.Println("deletefunc:", words)

	words = map[string]int{}
	fmt.Println("clear:", words, len(words))
	words["again"] = 7
	fmt.Println("after clear write:", words)

	// hex encode, decode, and dump.
	src := []byte("Hello, World!\n")
	enc := make([]byte, hex.EncodedLen(len(src)))
	fmt.Println("encode n:", hex.Encode(enc, src), string(enc))
	fmt.Println("roundtrip:", hex.EncodeToString(src) == string(enc))

	dec := make([]byte, hex.DecodedLen(len(enc)))
	n, err := hex.Decode(dec, enc)
	fmt.Printf("decode n: %d err: %v text: %q\n", n, err, string(dec[:n]))

	bad := []byte("48656c6c6fZZ")
	short := make([]byte, 20)
	n, err = hex.Decode(short, bad)
	fmt.Println("bad:", n, err)
	n, err = hex.Decode(short, []byte("abc"))
	fmt.Println("odd:", n, err)
	s, serr := hex.DecodeString("7a7A")
	fmt.Printf("decodestring: %q %v\n", string(s), serr)

	fmt.Print(hex.Dump([]byte("Hello, World!\n")))
	fmt.Print(hex.Dump([]byte("0123456789abcdefXYZ")))

	// binary varints round trip, including the signed encoding and the
	// error values Uvarint reports for truncated or overflowing input.
	buf := make([]byte, binary.MaxVarintLen64)
	for _, v := range []uint64{0, 1, 127, 128, 255, 300,
		uint64(1) << 20, uint64(1) << 40, uint64(1) << 63} {
		nn := binary.PutUvarint(buf, v)
		got, m := binary.Uvarint(buf[:nn])
		fmt.Printf("uvarint %d -> %d bytes, back %d n=%d\n", v, nn, got, m)
	}
	for _, v := range []int64{0, 1, -1, -64, 63, -123456789,
		int64(1) << 40, -(int64(1) << 40)} {
		nn := binary.PutVarint(buf, v)
		got, m := binary.Varint(buf[:nn])
		fmt.Printf("varint %d -> %d bytes, back %d n=%d\n", v, nn, got, m)
	}
	tv, tn := binary.Uvarint([]byte{0x80, 0x80})
	fmt.Println("truncated:", tv, tn)
	ev, en := binary.Uvarint(nil)
	fmt.Println("empty:", ev, en)
	over := make([]byte, 11)
	for i := range over {
		over[i] = 0x80
	}
	ov, on := binary.Uvarint(over)
	fmt.Println("overflow:", ov, on)

	var app []byte
	app = binary.AppendUvarint(app, 300)
	app = binary.AppendVarint(app, -5)
	app = binary.AppendUvarint(app, 1)
	fmt.Println("append:", app)
	a, an := binary.Uvarint(app)
	app = app[an:]
	bb, bn := binary.Varint(app)
	app = app[bn:]
	cc, cn := binary.Uvarint(app)
	fmt.Println("appended:", a, bb, cc, cn)

	// File.ReadDir shares the directory stream with Readdir and only reports
	// io.EOF when a call returns nothing.
	dir, err := os.MkdirTemp("", "m17dir*")
	if err != nil {
		fmt.Println("mkdirtemp:", err)
		return
	}
	for _, name := range []string{"alpha", "beta", "gamma", "delta"} {
		os.WriteFile(dir+"/"+name, []byte("x"), 0644)
	}
	os.Mkdir(dir+"/sub", 0755)

	df, _ := os.Open(dir)
	first, ferr := df.ReadDir(2)
	fmt.Println("readdir 2:", len(first), ferr)
	firstNames := []string{}
	for _, e := range first {
		firstNames = append(firstNames, e.Name())
	}
	sort.Strings(firstNames)
	fmt.Println("  ", firstNames)
	rest, rerr := df.ReadDir(100)
	names := []string{}
	for _, e := range rest {
		names = append(names, e.Name())
	}
	sort.Strings(names)
	fmt.Println("readdir rest:", len(rest), rerr, names)
	end, eerr := df.ReadDir(1)
	fmt.Println("readdir end:", len(end), eerr)
	df.Close()

	// Readdir also returns a nil error for a short non-empty result.
	df2, _ := os.Open(dir)
	infos, ierr := df2.Readdir(2)
	fmt.Println("readdir info 2:", len(infos), ierr)
	more, merr := df2.Readdir(100)
	fmt.Println("readdir info rest:", len(more), merr)
	df2.Close()

	os.RemoveAll(dir)
}
