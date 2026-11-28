// contributor: zenobiatranoss
package main

import (
	"fmt"
	"os"
	"sort"
)

func main() {
	// ReadAt reads without moving the offset and reports EOF on a short read.
	path := "/tmp/opencode/m16_readat.txt"
	os.WriteFile(path, []byte("hello world"), 0644)
	f, err := os.Open(path)
	if err != nil {
		fmt.Println("open:", err)
		return
	}
	buf := make([]byte, 5)
	n, rerr := f.ReadAt(buf, 6)
	fmt.Printf("readat6: %d %q %v\n", n, string(buf[:n]), rerr)
	n, rerr = f.ReadAt(buf, 8)
	fmt.Printf("readat8: %d %q %v\n", n, string(buf[:n]), rerr)
	n, rerr = f.ReadAt(buf, 0)
	fmt.Printf("readat0: %d %q %v\n", n, string(buf[:n]), rerr)
	_, rerr = f.ReadAt(buf, -1)
	fmt.Println("readatneg:", rerr)
	pos, _ := f.Seek(0, 1)
	fmt.Println("offset:", pos)
	f.Close()

	// WriteAt writes in place without moving the offset.
	wf, err := os.Create(path)
	if err != nil {
		fmt.Println("create:", err)
		return
	}
	wf.WriteString("0123456789")
	n, werr := wf.WriteAt([]byte("XYZ"), 3)
	fmt.Printf("writeat: %d %v\n", n, werr)
	_, werr = wf.WriteAt([]byte("q"), -2)
	fmt.Println("writeatneg:", werr)
	pos, _ = wf.Seek(0, 1)
	fmt.Println("woffset:", pos)
	wf.Close()
	back, _ := os.ReadFile(path)
	fmt.Printf("back: %q\n", string(back))
	os.Remove(path)

	// Readdir keeps its place across calls and returns io.EOF when n is not
	// reached. sort the names because directory order is filesystem specific.
	dir, err := os.MkdirTemp("", "readdir*")
	if err != nil {
		fmt.Println("mkdirtemp:", err)
		return
	}
	for _, name := range []string{"alpha.txt", "beta.txt", "gamma.txt"} {
		os.WriteFile(dir+"/"+name, []byte("x"), 0644)
	}
	os.Mkdir(dir+"/sub", 0755)

	df, err := os.Open(dir)
	if err != nil {
		fmt.Println("opendir:", err)
		return
	}
	var all []string
	first, ferr := df.Readdir(2)
	fmt.Println("first count:", len(first), "err:", ferr)
	for _, fi := range first {
		all = append(all, fmt.Sprintf("%s dir=%v", fi.Name(), fi.IsDir()))
	}
	rest, rerr2 := df.Readdir(-1)
	fmt.Println("rest count:", len(rest), "err:", rerr2)
	for _, fi := range rest {
		all = append(all, fmt.Sprintf("%s dir=%v", fi.Name(), fi.IsDir()))
	}
	sort.Strings(all)
	for _, s := range all {
		fmt.Println(" ", s)
	}
	// a call at end of directory returns io.EOF for n > 0.
	empty, eerr := df.Readdir(3)
	fmt.Println("end:", len(empty), eerr)
	df.Close()

	// Readdirnames returns the same names as strings.
	df2, _ := os.Open(dir)
	names, nerr := df2.Readdirnames(-1)
	sort.Strings(names)
	fmt.Println("names:", names, nerr)
	one, oneerr := df2.Readdirnames(1)
	fmt.Println("after end:", len(one), oneerr)
	df2.Close()

	// Readdir on a regular file fails.
	reg, _ := os.Open("/etc/hostname")
	_, baderr := reg.Readdir(1)
	fmt.Println("nondir:", baderr)
	reg.Close()

	os.RemoveAll(dir)
}
