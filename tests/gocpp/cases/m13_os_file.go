// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
	"io"
	"os"
)

func main() {
	dir := "goc_m13_tmp_os"
	os.RemoveAll(dir)
	if err := os.MkdirAll(dir+"/sub", 0o755); err != nil {
		fmt.Println("mkdir:", err)
		return
	}
	path := dir + "/data.txt"

	f, err := os.Create(path)
	if err != nil {
		fmt.Println("create:", err)
		return
	}
	fmt.Println(f.Name())
	n, err := f.WriteString("hello\n")
	fmt.Println(n, err)
	n, err = f.Write([]byte("world\n"))
	fmt.Println(n, err)
	if err := f.Chmod(0o640); err != nil {
		fmt.Println("chmod:", err)
	}
	if err := f.Sync(); err != nil {
		fmt.Println("sync:", err)
	}
	info, err := f.Stat()
	fmt.Println(info.Size(), info.IsDir(), info.Mode(), err)
	if err := f.Truncate(3); err != nil {
		fmt.Println("truncate:", err)
	}
	info, _ = f.Stat()
	fmt.Println(info.Size())
	if err := f.Close(); err != nil {
		fmt.Println("close:", err)
	}

	f, err = os.Open(path)
	if err != nil {
		fmt.Println("open:", err)
		return
	}
	buf := make([]byte, 5)
	n, err = f.Read(buf)
	fmt.Println(n, string(buf[:n]), err)
	n, err = f.Read(buf)
	fmt.Println(n, err, errors.Is(err, io.EOF))
	pos, err := f.Seek(0, io.SeekStart)
	fmt.Println(pos, err)
	n, err = f.Read(buf)
	fmt.Println(n, string(buf[:n]), err)
	pos, err = f.Seek(0, io.SeekEnd)
	fmt.Println(pos, err)
	f.Close()

	n, err = os.Stdout.WriteString("stdout write\n")
	fmt.Println(n, err)
	read, err := os.Stdin.Read(buf)
	fmt.Println(read, err, errors.Is(err, io.EOF))

	info, err = os.Stat(path)
	fmt.Println(info.Name(), info.Size(), info.IsDir(), info.Mode(), err)
	fmt.Println(info.Mode().Perm(), info.Mode().IsRegular(), info.Mode().IsDir())

	if err := os.MkdirAll(dir+"/sub/nested", 0o755); err != nil {
		fmt.Println("mkdir nested:", err)
	}
	if err := os.WriteFile(dir+"/sub/note.md", []byte("note"), 0o600); err != nil {
		fmt.Println("write:", err)
	}
	entries, err := os.ReadDir(dir + "/sub")
	fmt.Println(len(entries), err)
	for _, e := range entries {
		fmt.Println(e.Name(), e.IsDir(), e.Type())
		if !e.IsDir() {
			sub, ierr := e.Info()
			fmt.Println(sub.Name(), sub.Size(), sub.Mode().Perm(), ierr)
		}
	}

	if err := os.Rename(path, dir+"/moved.txt"); err != nil {
		fmt.Println("rename:", err)
	}
	if _, err := os.Stat(path); err != nil {
		fmt.Println(err, os.IsNotExist(err), errors.Is(err, os.ErrNotExist))
	}
	if _, err := os.Stat(dir + "/moved.txt"); err != nil {
		fmt.Println("moved missing:", err)
	}
	if err := os.Remove(dir + "/moved.txt"); err != nil {
		fmt.Println("remove:", err)
	}

	tmpdir, err := os.MkdirTemp(dir, "tmp*")
	fmt.Println(err, tmpdir[:len(dir)+4] == dir+"/tmp")
	tmpfile, err := os.CreateTemp(dir, "file-*")
	name := tmpfile.Name()
	fmt.Println(err, name[:len(dir)+6] == dir+"/file-")
	n, err = tmpfile.WriteString("temp")
	fmt.Println(n, err)
	tmpfile.Close()
	os.Remove(name)
	os.Remove(tmpdir)

	if err := os.RemoveAll(dir); err != nil {
		fmt.Println("removeall:", err)
	}
}
