// contributor: zenobiatranoss
package main

import "fmt"

func leaf() {
	defer fmt.Println("leaf defer")
	panic("leaf")
}

func middle() {
	defer fmt.Println("middle defer")
	leaf()
	fmt.Println("unreachable middle")
}

func main() {
	defer fmt.Println("main defer")
	fmt.Println("start")
	middle()
	fmt.Println("unreachable main")
}
