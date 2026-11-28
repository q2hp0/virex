// contributor: zenobiatranoss
package main

import "fmt"

func direct() {
	defer recover()
	panic("swallowed")
}

func main() {
	defer fmt.Println("main defer")
	fmt.Println("before")
	direct()
	fmt.Println("unreachable")
}
