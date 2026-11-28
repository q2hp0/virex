// contributor: zenobiatranoss
package main

import "fmt"

func boom(n int) (out string) {
	switch n {
	case 1:
		defer fmt.Println("defer one")
		return "one"
	case 2:
		panic("boom")
	default:
		return "other"
	}
}

func handler() {
	if r := recover(); r != nil {
		fmt.Println("recovered", r)
	}
}

func guarded(n int) {
	defer handler()
	boom(n)
}

func main() {
	fmt.Println(boom(1))
	fmt.Println(boom(3))
	guarded(2)
}
