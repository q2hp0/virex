// contributor: zenobiatranoss
package main

import (
	"bufio"
	"fmt"
	"net/textproto"
	"os"
)

func main() {
	w := bufio.NewWriter(os.Stdout)
	tw := textproto.NewWriter(w)
	err := tw.PrintfLine("hello %s %d", "world", 7)
	fmt.Println(err == nil)
	err = tw.PrintfLine("plain")
	fmt.Println(err == nil)
	_ = tw.W
}
