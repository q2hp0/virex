// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	sum := 0
	for i := 0; i < 10; i++ {
		if i%2 == 0 {
			continue
		}
		sum += i
	}
	fmt.Println(sum)

	n := 0
	for n < 3 {
		n++
	}
	fmt.Println(n)

	k := 0
	for {
		k++
		if k == 4 {
			break
		}
	}
	fmt.Println(k)

	x := 5
	if x > 3 {
		fmt.Println("big")
	} else {
		fmt.Println("small")
	}

	if y := x * 2; y > 8 {
		fmt.Println("y", y)
	}
}
