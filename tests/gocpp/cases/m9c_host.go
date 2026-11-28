// contributor: zenobiatranoss
package main

import (
	"crypto/md5"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"os"
	"path/filepath"
	"sort"
)

func main() {
	sum := md5.Sum([]byte("hello"))
	fmt.Println(hex.EncodeToString(sum[:]))

	buf := make([]byte, 8)
	binary.LittleEndian.PutUint16(buf, 0x1234)
	binary.LittleEndian.PutUint32(buf[2:], 0xdeadbeef)
	fmt.Printf("%x\n", buf)
	fmt.Println(binary.LittleEndian.Uint16(buf), binary.LittleEndian.Uint32(buf[2:]))
	binary.BigEndian.PutUint64(buf, 0x0102030405060708)
	fmt.Printf("%x\n", buf)
	fmt.Println(binary.BigEndian.Uint64(buf))

	os.Setenv("GOC_TEST", "value")
	fmt.Println(os.Getenv("GOC_TEST"))
	os.Unsetenv("GOC_TEST")
	fmt.Println(os.Getenv("GOC_TEST") == "")
	home, err := os.UserHomeDir()
	fmt.Println(home != "", err)
	host, err := os.Hostname()
	fmt.Println(host != "", err)
	exe, err := os.Executable()
	fmt.Println(filepath.Base(exe) != "", err)
	fmt.Println(len(os.Environ()) > 0)
	fmt.Println(os.Setenv("A=B", "x"))

	d, f := filepath.Split("/a/b/c.txt")
	fmt.Println(d, f)
	fmt.Println(filepath.SplitList("a::b"))
	fmt.Println(filepath.SplitList(""))
	abs, err := filepath.Abs("x/y")
	fmt.Println(filepath.Base(abs), err)

	nums := []int{3, 1, 2}
	fmt.Println(sort.IntsAreSorted(nums))
	sort.Ints(nums)
	fmt.Println(nums, sort.IntsAreSorted(nums))
	names := []string{"b", "a"}
	fmt.Println(sort.StringsAreSorted(names))
	sort.Strings(names)
	fmt.Println(names, sort.StringsAreSorted(names))
	floats := []float64{2.5, 1.5}
	fmt.Println(sort.Float64sAreSorted(floats))
	sort.Float64s(floats)
	fmt.Println(floats, sort.Float64sAreSorted(floats))
	fmt.Println(sort.SearchStrings(names, "b"), sort.SearchFloat64s(floats, 2.5))
}
