// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sync"
)

func main() {
	fmt.Println("before")
	// a nil *sync.Mutex panics before the lock is taken.
	var mu *sync.Mutex
	mu.Lock()
	fmt.Println("after")
}
