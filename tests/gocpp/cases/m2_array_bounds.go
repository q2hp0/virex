// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	a := [3]int{1, 2, 3}
	fmt.Println(a[0:2])
	b := a[0:1:2]
	fmt.Println(b, len(b), cap(b))

	fmt.Println("before")
	m := 9
	_ = a[0:1:m]
	fmt.Println("after")
}
