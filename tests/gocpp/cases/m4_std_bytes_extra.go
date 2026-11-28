// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
)

func main() {
	a := []byte{'a', 'b', 'a', 'b'}
	b := []byte{'a', 'b'}
	fmt.Println(bytes.Count(a, b))
	fmt.Println(bytes.LastIndex(a, b))
	fmt.Println(bytes.Count(a, []byte{}))
	fmt.Println(bytes.LastIndex(a, []byte{}))
}
