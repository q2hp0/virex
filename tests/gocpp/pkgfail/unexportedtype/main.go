// contributor: zenobiatranoss
package main

import "example.com/unexportedtype/x"

func main() {
	var v x.secret
	println(v.N)
}
