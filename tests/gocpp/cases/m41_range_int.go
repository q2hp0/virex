// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	for i := range 4 {
		fmt.Println(i)
	}
	for range 2 {
		fmt.Println("blank")
	}
	n := 3
	for j := range n {
		fmt.Println(j)
	}
	var u uint = 2
	for k := range u {
		fmt.Println(k)
	}
	sum := 0
L:
	for i := range 6 {
		if i%2 == 0 {
			continue L
		}
		if i > 3 {
			break L
		}
		sum += i
	}
	fmt.Println(sum)
}
