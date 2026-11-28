// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	var f func()
	fmt.Println("before")
	f()
	fmt.Println("after")
}
