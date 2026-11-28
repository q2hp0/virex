// contributor: zenobiatranoss
package main

import (
	"crypto/subtle"
	"fmt"
)

func main() {
	fmt.Println(subtle.ConstantTimeCompare([]byte("abc"), []byte("abc")))
	fmt.Println(subtle.ConstantTimeCompare([]byte("abc"), []byte("abd")))
	fmt.Println(subtle.ConstantTimeCompare([]byte("abc"), []byte("ab")))
	fmt.Println(subtle.ConstantTimeByteEq(1, 1), subtle.ConstantTimeByteEq(1, 2))
	fmt.Println(subtle.ConstantTimeEq(5, 5), subtle.ConstantTimeEq(5, 6))
	fmt.Println(subtle.ConstantTimeLessOrEq(1, 2), subtle.ConstantTimeLessOrEq(2, 2), subtle.ConstantTimeLessOrEq(3, 2))
	fmt.Println(subtle.ConstantTimeSelect(1, 10, 20), subtle.ConstantTimeSelect(0, 10, 20))
	x := []byte{1, 2, 3}
	y := []byte{9, 8, 7}
	subtle.ConstantTimeCopy(1, x, y)
	fmt.Println(x[0], x[1], x[2])
	x2 := []byte{1, 2, 3}
	subtle.ConstantTimeCopy(0, x2, y)
	fmt.Println(x2[0], x2[1], x2[2])
}
