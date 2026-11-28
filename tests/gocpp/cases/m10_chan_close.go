// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	ch := make(chan int, 3)
	ch <- 1
	ch <- 2
	fmt.Println(len(ch), cap(ch))
	close(ch)
	for i := 0; i < 4; i++ {
		v, ok := <-ch
		fmt.Println(v, ok)
	}
	fmt.Println(len(ch), cap(ch))

	var nilch chan int
	fmt.Println(nilch == nil)
	fmt.Println(ch == nil)
}
