// contributor: zenobiatranoss
package main

import (
	"fmt"
	"io"
	"io/ioutil"
	"os"
	"strings"
)

func main() {
	dir, err := ioutil.TempDir("", "gocpp-ioutil-")
	fmt.Println(err == nil, len(dir) > 0)

	name := dir + "/a.txt"
	err = ioutil.WriteFile(name, []byte("hello"), 0644)
	fmt.Println(err == nil)

	b, err := ioutil.ReadFile(name)
	fmt.Println(string(b), err == nil)

	n, err := io.Copy(ioutil.Discard, strings.NewReader("abc"))
	fmt.Println(n, err == nil)

	all, err := ioutil.ReadAll(strings.NewReader("xyz"))
	fmt.Println(string(all), err == nil)

	f, err := ioutil.TempFile(dir, "tf-")
	fmt.Println(err == nil, f != nil)
	f.WriteString("ok")
	f.Close()

	rc := ioutil.NopCloser(strings.NewReader("hi"))
	buf := make([]byte, 2)
	rc.Read(buf)
	fmt.Println(string(buf))
	rc.Close()

	rdDir := dir + "/rd"
	os.Mkdir(rdDir, 0755)
	ioutil.WriteFile(rdDir+"/b.txt", []byte("b"), 0644)
	ioutil.WriteFile(rdDir+"/a.txt", []byte("a"), 0644)
	os.Mkdir(rdDir+"/cdir", 0755)
	infos, err := ioutil.ReadDir(rdDir)
	fmt.Println(err == nil, len(infos))
	for _, fi := range infos {
		fmt.Println(fi.Name(), fi.IsDir(), fi.Size() >= 0)
	}

	os.Remove(name)
	os.RemoveAll(dir)
}
