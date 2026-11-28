// contributor: zenobiatranoss
package main

import "fmt"

type A map[string]B
type B map[string]A

func (a A) size() int { return len(a) }

func main() {
	var nilm map[string]int
	fmt.Println(nilm == nil)
	mk := make(map[string]int)
	fmt.Println(mk == nil, len(mk))
	mk["x"] = 1
	fmt.Println(mk == nil, len(mk))

	var nilA A
	fmt.Println(nilA == nil, nilA.size())
	a := A{"k": B{"j": A{}}}
	fmt.Println(len(a), len(a["k"]), a.size())
	b := B{"z": A{}}
	a["m"] = b
	fmt.Println(len(a), len(a["m"]))
}
