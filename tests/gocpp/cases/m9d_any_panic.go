// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	var a any
	fmt.Println("start")
	var s string = a.(string)
	fmt.Println(s)
}
