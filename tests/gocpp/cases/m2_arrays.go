// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	a := [4]int{10, 20, 30, 40}
	fmt.Println(a, len(a), cap(a))
	fmt.Println(a[0], a[3])
	a[2] = 99
	fmt.Println(a)

	var b [3]string
	fmt.Println(b, len(b))

	grid := [2][2]int{[2]int{1, 2}, [2]int{3, 4}}
	fmt.Println(grid, grid[1][0])
}
