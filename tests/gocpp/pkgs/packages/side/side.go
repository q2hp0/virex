// contributor: zenobiatranoss
package side

import "fmt"

var Loaded int

func init() {
	Loaded = 42
	fmt.Println("side init")
}
