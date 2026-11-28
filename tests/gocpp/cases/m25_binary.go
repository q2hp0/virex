// contributor: zenobiatranoss
package main

import (
	"bufio"
	"bytes"
	"encoding/binary"
	"fmt"
	"os"
)

type Mixed struct {
	A uint8
	B uint32
	C uint8
}

type Inner struct {
	X uint16
	Y uint8
}

type Nested struct {
	M  Mixed
	In Inner
	N  [2]Mixed
}

type MyInt int32
type MyUint uint64

type Named struct {
	ID   MyInt
	Mask MyUint
}

func main() {
	// binary.Size over every scalar width, plus the compound shapes.
	fmt.Println(binary.Size(true), binary.Size(int8(0)), binary.Size(uint8(0)))
	fmt.Println(binary.Size(int16(0)), binary.Size(uint16(0)), binary.Size(int32(0)))
	fmt.Println(binary.Size(uint32(0)), binary.Size(int64(0)), binary.Size(uint64(0)))
	fmt.Println(binary.Size(float32(0)), binary.Size(float64(0)), binary.Size(int(0)))
	fmt.Println(binary.Size(uint(0)), binary.Size(uintptr(0)))
	fmt.Println(binary.Size("text"), binary.Size([]uint16{1, 2, 3}))
	fmt.Println(binary.Size([4]uint16{}), binary.Size([]Mixed{}))
	fmt.Println(binary.Size(Inner{}), binary.Size(Mixed{}), binary.Size(Nested{}))
	fmt.Println(binary.Size(MyInt(0)), binary.Size(MyUint(0)), binary.Size(Named{}))
	fmt.Println(binary.Size(map[int]int{}), binary.Size(nil))

	// Size of pointers follows the nil rule.
	x := uint32(0)
	px := &x
	fmt.Println(binary.Size(px), binary.Size(&[2]uint16{}))
	var nilp *uint32
	fmt.Println(binary.Size(nilp))
	var nilstruct *Mixed
	fmt.Println(binary.Size(nilstruct))
	sl := []uint16{1, 2}
	psl := &sl
	fmt.Println(binary.Size(psl))
	var nilsl *[]uint16
	fmt.Println(binary.Size(nilsl))

	// Write and read a struct whose c++ layout has alignment padding.
	m := Mixed{A: 1, B: 0x11223344, C: 5}
	var b bytes.Buffer
	fmt.Println(binary.Write(&b, binary.BigEndian, m))
	fmt.Printf("%x\n", b.Bytes())
	var mback Mixed
	fmt.Println(binary.Read(bytes.NewReader(b.Bytes()), binary.BigEndian, &mback))
	fmt.Println(mback.A, mback.B, mback.C)

	// Slices of structs round trip through both byte orders.
	ms := []Mixed{{1, 2, 3}, {4, 5, 6}}
	b.Reset()
	fmt.Println(binary.Write(&b, binary.LittleEndian, ms))
	fmt.Printf("%x\n", b.Bytes())
	back := make([]Mixed, 2)
	fmt.Println(binary.Read(bytes.NewReader(b.Bytes()), binary.LittleEndian, back))
	fmt.Printf("%v\n", back)

	// Nested structs and arrays of structs.
	n := Nested{
		M:  Mixed{9, 0xaabbccdd, 8},
		In: Inner{0x1234, 7},
		N:  [2]Mixed{{1, 2, 3}, {4, 5, 6}},
	}
	fmt.Println(binary.Size(n))
	b.Reset()
	fmt.Println(binary.Write(&b, binary.BigEndian, n))
	fmt.Printf("%x\n", b.Bytes())
	var nb Nested
	fmt.Println(binary.Read(bytes.NewReader(b.Bytes()), binary.BigEndian, &nb))
	fmt.Println(nb.M.A, nb.M.B, nb.M.C, nb.In.X, nb.In.Y)
	fmt.Println(nb.N[0].A, nb.N[0].B, nb.N[0].C, nb.N[1].A, nb.N[1].B, nb.N[1].C)

	// Named scalar types keep their widths.
	var mi MyInt = -3
	b.Reset()
	fmt.Println(binary.Write(&b, binary.BigEndian, mi))
	fmt.Printf("%x\n", b.Bytes())
	var mi2 MyInt
	fmt.Println(binary.Read(bytes.NewReader(b.Bytes()), binary.BigEndian, &mi2), mi2)
	fmt.Println(binary.Size(mi), binary.Size(&mi))

	// Arrays of arrays.
	var aa [2][2]uint16 = [2][2]uint16{{1, 2}, {3, 4}}
	fmt.Println(binary.Size(aa))
	b.Reset()
	fmt.Println(binary.Write(&b, binary.BigEndian, aa))
	fmt.Printf("%x\n", b.Bytes())
	var aa2 [2][2]uint16
	fmt.Println(binary.Read(bytes.NewReader(b.Bytes()), binary.BigEndian, &aa2), aa2)

	// Reading into a pointer to a slice reuses the existing elements.
	psl2 := make([]uint16, 3)
	fmt.Println(binary.Read(bytes.NewReader([]byte{0, 1, 0, 2, 0, 3}), binary.BigEndian, &psl2), psl2)

	// Writing through a pointer to a slice writes the pointed-to slice.
	s2 := []uint16{0x0102, 0x0304}
	b.Reset()
	fmt.Println(binary.Write(&b, binary.BigEndian, &s2))
	fmt.Printf("%x\n", b.Bytes())

	// ByteOrder methods.
	fmt.Println(binary.BigEndian.Uint16([]byte{1, 2}), binary.LittleEndian.Uint16([]byte{1, 2}))
	fmt.Println(binary.BigEndian.Uint32([]byte{1, 2, 3, 4}), binary.LittleEndian.Uint32([]byte{1, 2, 3, 4}))
	fmt.Println(binary.BigEndian.Uint64([]byte{1, 2, 3, 4, 5, 6, 7, 8}))
	fmt.Println(binary.LittleEndian.Uint64([]byte{1, 2, 3, 4, 5, 6, 7, 8}))
	buf := make([]byte, 8)
	binary.BigEndian.PutUint16(buf, 0x1234)
	binary.LittleEndian.PutUint32(buf[2:], 0xdeadbeef)
	fmt.Printf("%x\n", buf)
	out := binary.BigEndian.AppendUint16(nil, 0xabcd)
	out = binary.LittleEndian.AppendUint32(out, 0x01020304)
	out = binary.BigEndian.AppendUint64(out, 0x0102030405060708)
	fmt.Printf("%x\n", out)
	fmt.Println(binary.BigEndian.String(), binary.LittleEndian.String())
	fmt.Println(binary.NativeEndian.String())

	// Error strings for unsupported shapes.
	var eb bytes.Buffer
	var str string
	fmt.Println(binary.Read(&eb, binary.BigEndian, &str))
	var mp map[int]int
	fmt.Println(binary.Write(&eb, binary.BigEndian, mp))
	fmt.Println(binary.Write(&eb, binary.BigEndian, "x"))
	var pp **uint16
	fmt.Println(binary.Read(&eb, binary.BigEndian, pp))
	var inner Inner
	fmt.Println(binary.Read(&eb, binary.BigEndian, inner))
	fmt.Println(binary.Write(&eb, binary.BigEndian, nilsl))

	// Short reads: io.EOF only when no bytes arrive, io.ErrUnexpectedEOF after.
	var short uint32
	fmt.Println(binary.Read(bytes.NewReader(nil), binary.BigEndian, &short))
	fmt.Println(binary.Read(bytes.NewReader([]byte{1}), binary.BigEndian, &short))
	fmt.Println(binary.Read(bytes.NewReader([]byte{1, 2, 3}), binary.BigEndian, &short))

	// A buffered writer and reader work as the endpoints too.
	bpath := "/tmp/opencode/gocpp/m25_bufio.bin"
	bf, berr := os.Create(bpath)
	fmt.Println("create buffered", berr)
	bw := bufio.NewWriter(bf)
	fmt.Println(binary.Write(bw, binary.BigEndian, uint16(0xbeef)))
	fmt.Println("flush", bw.Flush())
	fmt.Println("close buffered", bf.Close())
	rf0, rerr := os.Open(bpath)
	fmt.Println("open buffered", rerr)
	var one uint16
	fmt.Println(binary.Read(bufio.NewReader(rf0), binary.BigEndian, &one), one)
	rf0.Close()
	os.Remove(bpath)

	// Files are ordinary readers and writers too.
	path := "/tmp/opencode/gocpp/m25_binary.bin"
	f, err := os.Create(path)
	fmt.Println("create", err)
	fmt.Println(binary.Write(f, binary.BigEndian, []Mixed{{7, 8, 9}, {10, 11, 12}}))
	fmt.Println("close", f.Close())
	rf, err := os.Open(path)
	fmt.Println("open", err)
	fback := make([]Mixed, 2)
	fmt.Println(binary.Read(rf, binary.BigEndian, fback), fback)
	rf.Close()
	os.Remove(path)
}
