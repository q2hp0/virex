// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	defer fmt.Println("cleanup")
	defer panic("from defer")
	fmt.Println("body")
}
