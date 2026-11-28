// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
	"log"
)

func main() {
	var b bytes.Buffer
	l := log.New(&b, "P:", 0)
	l.Print("hi")
	l.Println("there")
	fmt.Print(b.String())
}
