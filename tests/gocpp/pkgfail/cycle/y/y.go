// contributor: zenobiatranoss
package y

import "example.com/cycle/x"

func Value() int { return x.Value() + 1 }
