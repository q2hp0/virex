// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sync"
)

type counter struct {
	mu sync.RWMutex
	n  int
}

func (c *counter) Add(d int) {
	c.mu.Lock()
	c.n += d
	c.mu.Unlock()
}

func (c *counter) Get() int {
	c.mu.RLock()
	defer c.mu.RUnlock()
	return c.n
}

func main() {
	c := &counter{}
	var wg sync.WaitGroup
	for i := 0; i < 20; i++ {
		wg.Add(1)
		go func(n int) {
			defer wg.Done()
			c.Add(n)
		}(i)
	}
	wg.Wait()
	fmt.Println("val", c.Get())

	var rw sync.RWMutex
	rw.RLock()
	fmt.Println("rlocked")
	rw.RUnlock()
}
