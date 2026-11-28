// contributor: zenobiatranoss
package main

import "fmt"

type Point struct{ X, Y int }

type Box struct {
	Items []Point
	Names map[string]Point
}

func main() {
	m := map[string]Point{"a": {1, 2}, "b": {3, 4}}
	fmt.Println(m["a"].X, m["b"].Y)
	s := []map[string]Point{{"k": {5, 6}}}
	fmt.Println(s[0]["k"].X)
	n := map[string][]int{"x": {1, 2, 3}}
	fmt.Println(n["x"])
	b := Box{Items: []Point{{7, 8}}, Names: map[string]Point{"z": {9, 10}}}
	fmt.Println(b.Items[0].X, b.Names["z"].Y)
	mm := map[int][]Point{1: {{11, 12}}}
	fmt.Println(mm[1][0].Y)
}
