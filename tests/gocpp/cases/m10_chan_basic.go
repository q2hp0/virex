// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	ch := make(chan int)
	go func() {
		for i := 1; i <= 4; i++ {
			ch <- i * i
		}
		close(ch)
	}()
	for v := range ch {
		fmt.Println(v)
	}

	done := make(chan string, 1)
	done <- "buffered"
	fmt.Println(<-done)
	fmt.Println(len(done), cap(done))
}
