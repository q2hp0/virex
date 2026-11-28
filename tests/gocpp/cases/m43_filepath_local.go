// contributor: zenobiatranoss
package main

import (
	"fmt"
	"path/filepath"
)

func t(s string) {
	r, err := filepath.Localize(s)
	fmt.Println(filepath.IsLocal(s), r, err == nil)
}

func main() {
	for _, s := range []string{
		"", ".", "..", "a", "a/b", "a/../b", "../a", "/a",
		"a//b", "a/./b", "a/..", "a/../..", "a/b/..",
		"a/", "a/b/", "./a", "a/.", "./", "a\\b",
	} {
		t(s)
	}
}
