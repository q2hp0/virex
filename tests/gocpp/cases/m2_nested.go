// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	rows := [][]int{[]int{1, 2}, []int{3, 4, 5}}
	fmt.Println(rows, len(rows), len(rows[1]))
	rows[1][0] = 9
	fmt.Println(rows)

	var grid [][]string
	fmt.Println(grid, len(grid), grid == nil)
}
