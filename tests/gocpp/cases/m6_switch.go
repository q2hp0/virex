// contributor: zenobiatranoss
package main

import "fmt"

func classify(n int) string {
	switch {
	case n < 0:
		return "neg"
	case n == 0:
		return "zero"
	case n < 10:
		return "small"
	default:
		return "big"
	}
}

func terminates(n int) int {
	switch {
	case n < 5:
		return 1
	default:
		return 2
	}
}

func main() {
	for i := -1; i < 12; i += 4 {
		fmt.Println(i, classify(i))
	}

	x := 3
	switch x {
	case 1, 2:
		fmt.Println("low")
	case 3:
		fmt.Println("three")
		fallthrough
	case 4:
		fmt.Println("four")
	default:
		fmt.Println("other")
	}

	switch x {
	case 1:
		fmt.Println("one")
	default:
		fmt.Println("default")
	case 3:
		fmt.Println("three-late")
	}

	total := 0
	for i := 0; i < 5; i++ {
		switch i {
		case 2:
			break
		case 3:
			total += 100
		default:
			total += i
		}
		total += 1000
	}
	fmt.Println("total", total)

	sum := 0
	for i := 0; i < 6; i++ {
		switch i {
		case 1, 4:
			continue
		}
		sum += i
	}
	fmt.Println("sum", sum)

	switch s := "b"; s {
	case "a":
		fmt.Println("A")
	case "b":
		fmt.Println("B")
	}

	for i := 0; i < 3; i++ {
		switch i {
		case 0:
			switch i + 1 {
			case 1:
				fmt.Println("inner one")
			default:
				fmt.Println("inner other")
			}
		case 1:
			fmt.Println("outer one")
		}
	}

	switch x {
	}

	switch 7 {
	case 1, 2, 3:
		fmt.Println("small")
	case 7:
		fmt.Println("seven")
	}

	// an empty case body does not fall through.
	for i := 0; i < 3; i++ {
		switch i {
		case 0:
		case 1:
			fmt.Println("empty-one")
		}
	}

	// break in an inner switch leaves only the inner switch.
	outer := 0
	for i := 0; i < 3; i++ {
		switch i {
		case 1:
			switch i {
			case 1:
				break
			}
			outer += 10
		}
		outer += 1
	}
	fmt.Println("outer", outer)

	// fallthrough into default.
	switch 9 {
	case 9:
		fmt.Println("nine")
		fallthrough
	default:
		fmt.Println("after-nine")
	}

	fmt.Println(terminates(2))
	fmt.Println(terminates(7))
}
