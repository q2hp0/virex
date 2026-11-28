// contributor: zenobiatranoss
package main

import "fmt"

const greeting = "hi"
const answer = 42

var counter int
var ratio float64
var flag bool
var text string

func main() {
	fmt.Println(greeting, answer, counter, ratio, flag, "|"+text+"|")
	const local = 3
	fmt.Println(local * answer)
}
