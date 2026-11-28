// contributor: zenobiatranoss
package main

import "fmt"

func div(a, b int) int {
	return a / b
}

func rem(a, b int) int {
	return a % b
}

func main() {
	fmt.Println(div(7, 2), div(-7, 2), div(7, -2), div(-7, -2))
	fmt.Println(rem(7, 2), rem(-7, 2), rem(7, -2), rem(-7, -2))
}
