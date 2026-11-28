// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	// forward and backward goto
	i := 0
	goto Start
Mid:
	fmt.Println("mid")
	goto End
Start:
	fmt.Println("start")
	if i == 0 {
		i++
		goto Mid
	}
End:
	fmt.Println("end")

	// labeled break/continue on nested for
Outer:
	for x := 0; x < 3; x++ {
		for y := 0; y < 3; y++ {
			if y == 1 {
				continue Outer
			}
			if x == 2 && y == 0 {
				break Outer
			}
			fmt.Println(x, y)
		}
		fmt.Println("no")
	}

	// labeled break on switch inside loop
Loop:
	for n := 0; n < 5; n++ {
		switch n {
		case 1:
			fmt.Println("one")
		case 3:
			break Loop
		default:
			fmt.Println(n)
		}
	}

	// labeled break on labeled switch
	v := 2
Switch:
	switch v {
	case 2:
		fmt.Println("two")
		break Switch
		fmt.Println("bad")
	default:
		fmt.Println("other")
	}

	// range with labeled break/continue
	arr := []int{5, 6, 7, 8}
R:
	for idx, val := range arr {
		if val == 7 {
			break R
		}
		if idx == 0 {
			fmt.Println("first", val)
			continue R
		}
		fmt.Println(idx, val)
	}

	// select with labeled break
	ch := make(chan int, 1)
	ch <- 9
Sel:
	for {
		select {
		case got := <-ch:
			fmt.Println(got)
			break Sel
		default:
			fmt.Println("default")
		}
	}
	fmt.Println("done")
}
