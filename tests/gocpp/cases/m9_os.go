// contributor: zenobiatranoss
package main

import (
	"fmt"
	"os"
)

func main() {
	dir := os.TempDir() + "/goc_m9_os"
	os.RemoveAll(dir)
	if err := os.MkdirAll(dir+"/a/b", 0o755); err != nil {
		fmt.Println("mkdir:", err)
		return
	}
	path := dir + "/a/b/file.txt"
	if err := os.WriteFile(path, []byte("hello\nworld\n"), 0o644); err != nil {
		fmt.Println("write:", err)
		return
	}
	data, err := os.ReadFile(path)
	fmt.Println(string(data), err)
	fmt.Println(len(data))

	if err := os.Rename(path, dir+"/moved.txt"); err != nil {
		fmt.Println("rename:", err)
	}
	_, err = os.ReadFile(path)
	fmt.Println(err)

	wd, err := os.Getwd()
	fmt.Println(len(wd) > 0, err)
	fmt.Println(os.TempDir() != "")

	if err := os.Chdir(dir); err != nil {
		fmt.Println("chdir:", err)
	}
	sub, err := os.Getwd()
	fmt.Println(sub, err)

	fmt.Println(len(os.Args) >= 1)
	for _, a := range os.Args[1:] {
		fmt.Println("arg", a)
	}

	if err := os.RemoveAll(dir); err != nil {
		fmt.Println("removeall:", err)
	}
	_, err = os.ReadFile(dir + "/moved.txt")
	fmt.Println(err)
}
