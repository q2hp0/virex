// contributor: zenobiatranoss
package main

import "example.com/unexported/x"

func main() {
	println(x.hidden())
}
