// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	var x int64 = 9223372036854775807
	x = x + 1
	fmt.Println(x)

	var y int32 = 2147483647
	y = y + 1
	fmt.Println(y)

	fmt.Println(1 << 62)
	fmt.Println((-1) >> 1)

	var m int64 = -9223372036854775807 - 1
	fmt.Println(m/-1, m%-1)
}
