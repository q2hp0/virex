// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	n, err := fmt.Print("a", 1, "b")
	fmt.Println()
	fmt.Println(n, err)

	n, err = fmt.Println("hello", "world")
	fmt.Println(n, err)

	n, err = fmt.Printf("%d:%s\n", 42, "ok")
	fmt.Println(n, err)

	n, err = fmt.Print()
	fmt.Println(n, err)

	n, err = fmt.Println()
	fmt.Println(n, err)

	n, err = fmt.Printf("%%")
	fmt.Println()
	fmt.Println(n, err)
}
