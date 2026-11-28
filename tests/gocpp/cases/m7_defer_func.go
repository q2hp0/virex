// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	g := func() { fmt.Println("deferred value") }
	defer g()
	defer func() { fmt.Println("deferred literal") }()

	x := 1
	defer func() {
		fmt.Println("captured", x)
	}()
	x = 9
	fmt.Println("body", x)
}
