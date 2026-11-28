// contributor: zenobiatranoss
package main

import (
	"crypto/hmac"
	"crypto/md5"
	"crypto/rand"
	"crypto/sha1"
	"crypto/sha256"
	"crypto/sha512"
	"fmt"
	"os"
	"path/filepath"
)

func main() {
	key := []byte("key")
	msg := []byte("The quick brown fox jumps over the lazy dog")

	mac := hmac.New(sha256.New, key)
	mac.Write(msg)
	d := mac.Sum(nil)
	fmt.Printf("%x\n", d)
	fmt.Printf("%v %v\n", hmac.Equal(d, d), hmac.Equal(d, []byte("x")))
	fmt.Printf("%d %d\n", mac.Size(), mac.BlockSize())

	mac.Write([]byte("more"))
	fmt.Printf("%x\n", mac.Sum(nil))
	mac.Reset()
	mac.Write(msg)
	fmt.Printf("%x\n", mac.Sum(nil))

	m2 := hmac.New(md5.New, key)
	m2.Write(msg)
	fmt.Printf("%x\n", m2.Sum(nil))

	m3 := hmac.New(sha1.New, key)
	m3.Write(msg)
	fmt.Printf("%x\n", m3.Sum(nil))

	m4 := hmac.New(sha512.New, key)
	m4.Write(msg)
	fmt.Printf("%x\n", m4.Sum(nil))

	long := make([]byte, 200)
	for i := range long {
		long[i] = byte('a' + i%26)
	}
	m5 := hmac.New(sha256.New, long)
	m5.Write(msg)
	fmt.Printf("%x\n", m5.Sum(nil))

	m6 := hmac.New(sha256.New, nil)
	m6.Write(nil)
	fmt.Printf("%x\n", m6.Sum(nil))

	buf := make([]byte, 32)
	n, err := rand.Read(buf)
	fmt.Printf("%d %v\n", n, err)

	base := "/tmp/opencode/gocpp/m22_fp"
	os.RemoveAll(base)
	os.MkdirAll(base+"/sub", 0o755)
	os.WriteFile(base+"/main.go", []byte("package main\n"), 0o644)
	os.WriteFile(base+"/other.txt", []byte("x"), 0o644)
	os.WriteFile(base+"/sub/one.txt", []byte("one"), 0o644)
	os.WriteFile(base+"/sub/two.txt", []byte("two"), 0o644)
	os.Symlink("main.go", base+"/link.go")
	os.Symlink("sub", base+"/sublink")

	for _, tc := range [][2]string{
		{"*.go", "main.go"},
		{"*.go", "main.txt"},
		{"a?c", "abc"},
		{"[a-c]x", "bx"},
		{"[^a-c]x", "dx"},
		{"[^a-c]x", "bx"},
		{"a\\*b", "a*b"},
		{"a/*/c", "a/b/c"},
		{"a/*/c", "a/b/d/c"},
		{"[", "x"},
		{"a[", "x"},
		{"*", "a/b"},
		{"[a-]x", "ax"},
		{"a\\", "a"},
	} {
		ok, err := filepath.Match(tc[0], tc[1])
		fmt.Printf("%q %q -> %v %v\n", tc[0], tc[1], ok, err)
	}

	for _, p := range []string{
		base + "/*.go",
		base + "/sub/*.txt",
		base + "/no-such-*",
		base + "/a[b",
		base + "/sublink/*.txt",
	} {
		m, err := filepath.Glob(p)
		fmt.Printf("glob %q -> %v %v\n", p, m, err)
	}

	for _, tc := range [][2]string{
		{"/a/b", "/a/b/c"},
		{"/a/b", "/a/c"},
		{"/a/b/", "/a/b"},
		{"/a/b", "/a"},
		{"a/b", "a/c"},
		{"/a", "b"},
		{".", "a/b"},
		{"a/b", "."},
	} {
		r, err := filepath.Rel(tc[0], tc[1])
		fmt.Printf("rel %q %q -> %q %v\n", tc[0], tc[1], r, err)
	}

	fmt.Printf("isabs %v %v\n", filepath.IsAbs("/x"), filepath.IsAbs("x"))
	fmt.Printf("vol %q\n", filepath.VolumeName("/x"))
	fmt.Printf("slash %q %q\n", filepath.ToSlash("a/b"),
		filepath.FromSlash("a/b"))
	fmt.Printf("prefix %v %v\n", filepath.HasPrefix("/a/b", "/a"),
		filepath.HasPrefix("/a/b", "a"))

	for _, p := range []string{base, base + "/link.go", base + "/sublink",
		base + "/sublink/one.txt", base + "/missing/x"} {
		e, err := filepath.EvalSymlinks(p)
		fmt.Printf("eval %q -> %q %v\n", p, e, err)
	}
}
