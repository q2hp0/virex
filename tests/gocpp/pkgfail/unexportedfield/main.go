// contributor: zenobiatranoss
package main

import "example.com/unexportedfield/x"

func main() {
	v := x.Visible{hidden: 1}
	println(v.N)
}
