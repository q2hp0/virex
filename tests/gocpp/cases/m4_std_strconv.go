// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strconv"
)

func main() {
	fmt.Println(strconv.FormatBool(true), strconv.FormatBool(false))
	fmt.Println(strconv.FormatInt(-42, 10))
	fmt.Println(strconv.FormatInt(255, 16))
	fmt.Println(strconv.FormatInt(7, 2))
}
