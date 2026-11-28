// contributor: zenobiatranoss
package main

import (
	"fmt"
	"os"
)

func main() {
	fmt.Println(os.Getenv("VIREX_GOC_UNSET_VALUE") == "")
	fmt.Println(len(os.Getenv("PATH")) > 0)
}
