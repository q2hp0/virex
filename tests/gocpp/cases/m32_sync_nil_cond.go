// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sync"
)

func main() {
	fmt.Println("before")
	// a nil *sync.Cond dereferences nil on the first method call.
	var c *sync.Cond
	c.Wait()
	fmt.Println("after")
}
