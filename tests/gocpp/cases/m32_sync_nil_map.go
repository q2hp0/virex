// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sync"
)

func main() {
	fmt.Println("before")
	// a nil *sync.Map panics before the entry is stored.
	var m *sync.Map
	m.Store("a", 1)
	fmt.Println("after")
}
