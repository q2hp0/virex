// contributor: zenobiatranoss
package x

import "example.com/cycle/y"

func Value() int { return y.Value() + 1 }
