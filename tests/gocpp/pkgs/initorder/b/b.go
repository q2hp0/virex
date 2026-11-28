// contributor: zenobiatranoss
package b

import (
	"fmt"

	"example.com/initorder/a"
)

var V = a.V * 10

func init() {
	V += 1
	fmt.Println("b init", V)
}
