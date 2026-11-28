// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
)

func main() {
	a := []byte{'a', 'b', 'c'}
	b := []byte{'a', 'b', 'c'}
	d := []byte{'a', 'b'}

	fmt.Println(bytes.Equal(a, b), bytes.Equal(a, d))
	fmt.Println(bytes.Compare(a, d))
	fmt.Println(bytes.Contains(a, d), bytes.Contains(a, []byte{'z'}))
	fmt.Println(bytes.Repeat([]byte{'x', 'y'}, 3))
}
