// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sync"
)

func main() {
	var once sync.Once
	count := 0
	for i := 0; i < 5; i++ {
		once.Do(func() {
			count++
		})
	}
	fmt.Println("once", count)

	var wg sync.WaitGroup
	var once2 sync.Once
	hits := 0
	for i := 0; i < 8; i++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			once2.Do(func() {
				hits++
			})
		}()
	}
	wg.Wait()
	fmt.Println("once2", hits)
}
