// contributor: zenobiatranoss
package main

import "fmt"

type Reader interface{ Read() int }
type Closer interface{ Close() int }
type ReadCloser interface {
	Reader
	Closer
}

type T struct{ n int }

func (t T) Read() int   { return t.n }
func (t *T) Close() int { t.n = 0; return 1 }

func main() {
	var rc ReadCloser = &T{n: 5}
	var r Reader = rc
	fmt.Println(r.Read())
	var r2 Reader = &T{n: 9}
	fmt.Println(r2.Read())
	var c Closer = rc
	fmt.Println(c.Close())
	fmt.Println(r.Read())

	var nilRC ReadCloser
	var nilR Reader = nilRC
	fmt.Println(nilR == nil)
	var anyv any = nilRC
	fmt.Println(anyv == nil)
	fmt.Println(anyv)
}
