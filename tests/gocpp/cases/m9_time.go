// contributor: zenobiatranoss
package main

import (
	"fmt"
	"time"
)

func main() {
	fmt.Println(int64(time.Nanosecond), int64(time.Microsecond))
	fmt.Println(int64(time.Millisecond), int64(time.Second))
	fmt.Println(int64(time.Minute), int64(time.Hour))
	time.Sleep(time.Millisecond)
	time.Sleep(0)
	fmt.Println("slept")
}
