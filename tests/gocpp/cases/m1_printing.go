// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	fmt.Print(1, 2)
	fmt.Println()
	fmt.Print(1, "x", 2, 3)
	fmt.Println()
	fmt.Println(1, "x", 2)

	s := fmt.Sprint("a", 1, 2)
	fmt.Println(s)

	t := fmt.Sprintf("%d-%s", 42, "z")
	fmt.Println(t)

	fmt.Println(fmt.Sprintln("p", 1))
}
