// contributor: zenobiatranoss
package main

import (
	"fmt"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

const root = "goc_m14_walk_tmp"

func build() {
	os.RemoveAll(root)
	os.MkdirAll(root+"/a/b", 0755)
	os.MkdirAll(root+"/c", 0700)
	os.WriteFile(root+"/a/one.txt", []byte("1"), 0644)
	os.WriteFile(root+"/a/b/two.txt", []byte("22"), 0644)
	os.WriteFile(root+"/c/three.txt", []byte("333"), 0600)
}

func main() {
	build()

	// full walk with relative names so the output is location independent
	var seen []string
	err := filepath.WalkDir(root, func(path string, d os.DirEntry, err error) error {
		if err != nil {
			return err
		}
		rel := strings.TrimPrefix(path, root)
		if rel == "" {
			rel = "."
		}
		kind := "file"
		if d.IsDir() {
			kind = "dir"
		}
		size := int64(0)
		if info, ierr := d.Info(); ierr == nil && info != nil {
			size = info.Size()
		}
		seen = append(seen, fmt.Sprintf("%s %s %d", rel, kind, size))
		return nil
	})
	fmt.Println("walk err:", err)
	sort.Strings(seen)
	for _, s := range seen {
		fmt.Println(s)
	}

	// the older filepath.Walk callback carries an os.FileInfo
	var walked []string
	werr := filepath.Walk(root, func(path string, info os.FileInfo, err error) error {
		if err != nil {
			return err
		}
		walked = append(walked, fmt.Sprintf("%s %v %d", filepath.Base(path),
			info.IsDir(), info.Size()))
		return nil
	})
	fmt.Println("walk err:", werr)
	sort.Strings(walked)
	for _, s := range walked {
		fmt.Println(s)
	}

	// SkipDir prunes a subtree
	var pruned []string
	pruneErr := filepath.WalkDir(root, func(path string, d os.DirEntry, err error) error {
		if err != nil {
			return err
		}
		base := filepath.Base(path)
		pruned = append(pruned, base)
		if d.IsDir() && base == "c" {
			return filepath.SkipDir
		}
		return nil
	})
	fmt.Println("prune err:", pruneErr)
	sort.Strings(pruned)
	fmt.Println("pruned:", strings.Join(pruned, ","))

	// SkipAll stops the walk and is not reported as an error
	count := 0
	sall := filepath.WalkDir(root, func(path string, d os.DirEntry, err error) error {
		count++
		if count == 2 {
			return filepath.SkipAll
		}
		return nil
	})
	fmt.Println("skipall err:", sall, "count:", count)

	// a callback error propagates out of the walk
	cerr := filepath.WalkDir(root, func(path string, d os.DirEntry, err error) error {
		if !d.IsDir() && filepath.Base(path) == "two.txt" {
			return fmt.Errorf("stop at %s", filepath.Base(path))
		}
		return nil
	})
	fmt.Println("callback err:", cerr)

	// mode changes and reporting
	os.Chmod(root+"/c", 0751)
	st, _ := os.Stat(root + "/c")
	fmt.Println("perm:", st.Mode().Perm(), st.Mode().String(), st.IsDir())

	// symlink and readlink
	link := root + "/link"
	os.Remove(link)
	if lerr := os.Symlink(root+"/c/three.txt", link); lerr != nil {
		fmt.Println("symlink:", lerr)
	}
	target, rerr := os.Readlink(link)
	fmt.Println("readlink:", target, rerr)
	lst, _ := os.Lstat(link)
	fmt.Println("is link:", lst.Mode()&os.ModeSymlink != 0)

	// a missing link reports os.ErrNotExist through errors.Is semantics
	if _, merr := os.Readlink(root + "/nope"); merr != nil {
		fmt.Println("missing link:", os.IsNotExist(merr))
	}

	// hard link shares the payload
	hard := root + "/hard"
	os.Remove(hard)
	if herr := os.Link(root+"/a/one.txt", hard); herr != nil {
		fmt.Println("link:", herr)
	}
	hb, _ := os.ReadFile(hard)
	fmt.Printf("hard=%q\n", string(hb))

	// truncate shortens a file
	os.Truncate(root+"/a/b/two.txt", 1)
	tb, _ := os.ReadFile(root + "/a/b/two.txt")
	fmt.Printf("trunc=%q\n", string(tb))

	// chtimes sets both stamps; a fixed instant keeps the year stable
	stamp := time.Unix(1000000000, 0).UTC()
	if terr := os.Chtimes(root+"/a/one.txt", stamp, stamp); terr != nil {
		fmt.Println("chtimes:", terr)
	}
	st2, _ := os.Stat(root + "/a/one.txt")
	fmt.Println("mtime:", st2.ModTime().UTC().Format(time.RFC3339))

	// the exported os sentinels keep a stable identity
	fmt.Println("sentinels:", os.ErrNotExist == os.ErrNotExist,
		os.ErrExist == os.ErrExist, os.ErrPermission == os.ErrPermission)
	fmt.Println("distinct:", os.ErrNotExist == os.ErrExist)

	// a missing root reaches the callback with the stat error
	nerr := filepath.WalkDir(root+"/absent", func(path string, d os.DirEntry, err error) error {
		fmt.Println("missing root:", filepath.Base(path), err != nil,
			os.IsNotExist(err))
		return nil
	})
	fmt.Println("missing walk err:", nerr)

	os.RemoveAll(root)
}
