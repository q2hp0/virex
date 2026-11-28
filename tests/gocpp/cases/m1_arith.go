// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	a := 17
	b := 5
	fmt.Println(a+b, a-b, a*b, a/b, a%b)
	fmt.Println(-a/b, -a%b, a%-b, -a%-b)
	fmt.Println(1<<10, 255>>4, 6&3, 6|3, 6^3, 6&^3)
	fmt.Println(1.5+2.25, 3.0/2.0, 2.0*3.5, 5.5-1.25)
	fmt.Println(!false, true && false, true || false)
	fmt.Println((1+2)*3, 10-2-3, 2*3+4/2)
}
