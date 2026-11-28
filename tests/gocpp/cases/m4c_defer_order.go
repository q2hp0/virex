// contributor: zenobiatranoss
package main

import "fmt"

func bump(p *int) {
	*p++
}

func bumped() (n int) {
	defer bump(&n)
	n = 3
	return
}

func order() {
	x := 1
	defer fmt.Println("first", x)
	defer fmt.Println("second", x)
	x = 9
	fmt.Println("body", x)
}

func loop() {
	for i := 0; i < 3; i++ {
		defer fmt.Println("loop", i)
	}
}

func pair() (a int, b string) {
	defer fmt.Println("pair defer")
	return 4, "y"
}

func main() {
	fmt.Println(bumped())
	order()
	loop()
	a, b := pair()
	fmt.Println(a, b)
}
