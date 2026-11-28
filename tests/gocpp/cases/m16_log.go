// contributor: zenobiatranoss
package main

import (
	"bytes"
	"fmt"
	"log"
	"os"
	"strings"
)

func main() {
	log.SetOutput(os.Stdout)
	log.SetFlags(0)
	log.SetPrefix("p: ")
	log.Print("hello", " ", 1)
	log.Println("a", 1, "b")
	log.Printf("%d-%s", 5, "x")
	fmt.Println("flags:", log.Flags(), "prefix:", log.Prefix())

	log.SetFlags(log.LstdFlags)
	fmt.Println("stdflags:", log.Flags())
	log.SetFlags(0)

	var b bytes.Buffer
	l := log.New(&b, "L ", log.Lmsgprefix)
	l.Println("msg")
	l.Printf("n=%d", 7)
	l.Print("tail")
	fmt.Print(b.String())

	var sb strings.Builder
	l2 := log.New(&sb, "> ", 0)
	l2.Println("one")
	l2.Println("two")
	fmt.Print(sb.String())

	l.SetPrefix("P ")
	l.SetFlags(0)
	l.Println("set")
	fmt.Print(b.String())

	var nl bytes.Buffer
	l3 := log.New(&nl, "", 0)
	l3.Output(2, "raw\n")
	l3.Output(2, "added")
	fmt.Print(nl.String())

	fmt.Println("new flags:", l2.Flags(), "new prefix:", l2.Prefix())
	fmt.Println("default is logger:", log.Default() != nil)
	fmt.Println("constants:", log.Ldate, log.Ltime, log.Lmicroseconds, log.Llongfile, log.Lshortfile, log.LUTC, log.Lmsgprefix, log.LstdFlags)
}
