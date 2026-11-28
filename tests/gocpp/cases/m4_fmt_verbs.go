// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	fmt.Printf("[%U][%#U][%U][%U][%U]\n", 9731, 9731, 0x1F600, 0, -1)
	fmt.Printf("[%10U][%-10U][%010U][%.4U][%.8U]\n", 65, 65, 65, 65, 65)
	fmt.Printf("[%+U][% U][%#x][%#o][%#b]\n", 65, 65, 255, 8, 5)

	fmt.Printf("[%[1]d %[1]x] [%[2]d %d] [%[1]d %d]\n", 42, 7)
	fmt.Printf("[%[3]*.[2]*[1]f]\n", 3.14159, 2, 10)
	fmt.Printf("[%*d][%*d][%.*f][%*.*f]\n",
		6, 42, -6, 42, 2, 3.14159, 8, 2, 3.14159)
	fmt.Printf("[%[1]*d] [%[2]*[1]d]\n", 6, 42)
	fmt.Printf("[%5[1]d]\n", 42)

	fmt.Printf("[%d %d]\n", 1)
	fmt.Printf("[%[4]d]\n", 1, 2, 3)
	fmt.Printf("[%[0]d][%[x]d]\n", 42)
	fmt.Printf("[%*d]\n", "x", 42)
	fmt.Printf("[%.*f]\n", "x", 1.5)
	fmt.Printf("[%%][%5%][%")
	fmt.Printf("]\n")

	// a width past the old fixed buffer exercises the heap path.
	fmt.Printf("[%600.2f]\n", 3.14159)
	fmt.Printf("[%2000.5e]\n", 1234.5)
}
