// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
)

func main() {
	e1 := errors.New("a")
	e2 := errors.New("b")
	fmt.Println(e1 == nil, errors.Is(e1, e1), errors.Unwrap(e1) == nil)
	j := errors.Join(e1, e2, nil)
	fmt.Println(j != nil)
	fmt.Println(errors.Is(j, e1), errors.Is(j, e2))
	fmt.Println(errors.Join(nil, nil) == nil)
}
