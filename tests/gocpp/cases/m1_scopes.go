// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	x := 1
	{
		x := 2
		fmt.Println(x)
	}
	fmt.Println(x)

	for i := 0; i < 2; i++ {
		x := i + 10
		fmt.Println(x)
	}

	if x > 0 {
		x := 99
		fmt.Println(x)
	}
	fmt.Println(x)
}
