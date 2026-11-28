// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	fmt.Printf("[%05d] [%-5d] [%+d] [% d]\n", 42, 42, 42, 42)
	fmt.Printf("%% %q %c %x %X %o %b\n", "a\tb", 9731, 255, 255, 8, 5)
	fmt.Printf("%.2f %.0f %e %g\n", 3.14159, 2.5, 1234.5, 0.0001)
	fmt.Printf("%v %v %v\n", 12, "s", true)
	fmt.Printf("%08.2f\n", -3.14159)
}
