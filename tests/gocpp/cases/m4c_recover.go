// contributor: zenobiatranoss
package main

import "fmt"

var caught string

func catch() {
	if r := recover(); r != nil {
		caught = fmt.Sprint(r)
	}
}

func safe() (n int) {
	defer catch()
	n = 5
	panic("boom")
	return
}

func twice() (out string) {
	defer catch()
	defer catch()
	panic("twice")
	return
}

func nilOutside() {
	if r := recover(); r != nil {
		fmt.Println("unexpected", r)
	}
	fmt.Println("recover outside defer is nil")
}

func main() {
	fmt.Println(safe())
	fmt.Println("caught:", caught)
	caught = ""
	fmt.Println(twice())
	fmt.Println("caught:", caught)
	nilOutside()
}
