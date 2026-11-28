// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	s := []int{5, 6, 7}
	for i, v := range s {
		fmt.Println(i, v)
	}
	for _, v := range s {
		fmt.Println(v * 2)
	}
	for range s {
		fmt.Println("tick")
	}

	a := [3]string{"a", "b", "c"}
	for i := range a {
		fmt.Println(i, a[i])
	}

	word := "hé😀"
	for i, r := range word {
		fmt.Println(i, r, string(r))
	}
}
