// contributor: zenobiatranoss
package main

import "fmt"

// a type parameter whose constraint has a string core type behaves like a
// string: len counts bytes, indexing yields a byte, and range decodes runes.

type Name string

func Size[T ~string](s T) int {
	return len(s)
}

func At[T ~string](s T, i int) byte {
	return s[i]
}

func Count[T ~string](s T) int {
	n := 0
	for range s {
		n += 1
	}
	return n
}

func Runes[T ~string](s T) []rune {
	out := make([]rune, 0, len(s))
	for _, r := range s {
		out = append(out, r)
	}
	return out
}

func Prefix[T ~string](s T, n int) T {
	return s[:n]
}

func Has[T ~string](s T, want byte) bool {
	for i := 0; i < len(s); i++ {
		if s[i] == want {
			return true
		}
	}
	return false
}

func main() {
	fmt.Println(Size("hello"))
	fmt.Println(Size(Name("héllo")))
	fmt.Println(At("hello", 1))
	fmt.Println(Count("hello"))
	fmt.Println(Count("héllo"))
	fmt.Println(Runes("héllo"))
	fmt.Println(Prefix("hello", 3))
	fmt.Println(Prefix(Name("abcdef"), 2))
	fmt.Println(Has("abc", 'b'))
	fmt.Println(Has("abc", 'z'))
}
