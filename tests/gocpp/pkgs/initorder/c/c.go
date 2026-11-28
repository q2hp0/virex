// contributor: zenobiatranoss
package c

import (
	"fmt"

	"example.com/initorder/b"
)

var V = b.V + 100

func init() {
	V += 1000
	fmt.Println("c init", V)
}
