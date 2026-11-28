// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
)

func main() {
	ne := errors.New
	e := ne("oops")
	fmt.Println(e != nil)
	fmt.Println(errors.Is(e, e))
	fmt.Println(errors.Unwrap(e) == nil)
}
