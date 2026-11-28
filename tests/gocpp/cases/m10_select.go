// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	a := make(chan int, 1)
	b := make(chan int, 1)

	select {
	case v := <-a:
		fmt.Println("a", v)
	case v := <-b:
		fmt.Println("b", v)
	default:
		fmt.Println("none")
	}

	a <- 10
	select {
	case v := <-a:
		fmt.Println("a", v)
	case v := <-b:
		fmt.Println("b", v)
	default:
		fmt.Println("none")
	}

	select {
	case a <- 20:
		fmt.Println("sent")
	default:
		fmt.Println("full")
	}
	select {
	case a <- 30:
		fmt.Println("sent")
	default:
		fmt.Println("full")
	}
	fmt.Println(<-a)

	b <- 5
	close(b)
	select {
	case v, ok := <-b:
		fmt.Println("b", v, ok)
	default:
		fmt.Println("none")
	}
}
