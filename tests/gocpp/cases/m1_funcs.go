// contributor: zenobiatranoss
package main

import "fmt"

func add(a, b int) int {
	return a + b
}

func factorial(n int) int {
	if n <= 1 {
		return 1
	}
	return n * factorial(n-1)
}

func gcd(a, b int) int {
	for b != 0 {
		a, b = b, a%b
	}
	return a
}

func main() {
	fmt.Println(add(2, 3), factorial(6), gcd(84, 30))
}
