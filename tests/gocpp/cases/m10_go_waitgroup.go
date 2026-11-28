// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sync"
)

func worker(id int, out chan<- int, wg *sync.WaitGroup) {
	defer wg.Done()
	out <- id * id
}

func main() {
	out := make(chan int, 5)
	var wg sync.WaitGroup
	for i := 0; i < 5; i++ {
		wg.Add(1)
		go worker(i, out, &wg)
	}
	wg.Wait()
	close(out)
	sum := 0
	count := 0
	for v := range out {
		sum += v
		count++
	}
	fmt.Println(count, sum)

	// per-iteration loop variables reach the goroutine by value.
	squares := make(chan int, 4)
	var wg2 sync.WaitGroup
	for i := 1; i <= 4; i++ {
		wg2.Add(1)
		go func(n int) {
			defer wg2.Done()
			squares <- n * n
		}(i)
	}
	wg2.Wait()
	close(squares)
	total := 0
	for v := range squares {
		total += v
	}
	fmt.Println(total)
}
