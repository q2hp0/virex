// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	fmt.Println("before numeric panic")
	panic(42)
}
