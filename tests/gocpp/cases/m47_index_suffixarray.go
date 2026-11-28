// contributor: zenobiatranoss
package main

import (
	"fmt"
	"index/suffixarray"
)

func main() {
	idx := suffixarray.New([]byte("banana"))
	fmt.Println(idx.Lookup([]byte("ana"), -1))
	fmt.Println(idx.Lookup([]byte("ana"), 1))
	fmt.Println(idx.Lookup([]byte("ban"), -1))
	fmt.Println(idx.Lookup([]byte("na"), -1))
	fmt.Println(idx.Lookup([]byte("x"), -1))
	fmt.Println(string(idx.Bytes()))

	fmt.Println(idx.Lookup([]byte(""), -1))
	fmt.Println(idx.Lookup([]byte(""), 2))
	fmt.Println(idx.Lookup([]byte("a"), -1))
	fmt.Println(idx.Lookup([]byte("anana"), -1))
	fmt.Println(idx.Lookup([]byte("z"), 5))
	fmt.Println(idx.Lookup([]byte("na"), 0))
	fmt.Println(idx.Lookup([]byte("na"), 5))

	idx2 := suffixarray.New([]byte("abracadabra"))
	fmt.Println(idx2.Lookup([]byte("abra"), -1))
	fmt.Println(idx2.Lookup([]byte("a"), 3))
	fmt.Println(string(idx2.Bytes()))
}
