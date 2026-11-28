// contributor: zenobiatranoss
package main

import "fmt"

func main() {
	var i64 int64 = 42
	var i32 int32 = int32(i64)
	var b byte = byte(65)
	var r rune = rune(233)
	var f64 float64 = float64(i32)
	var f32 float32 = float32(f64)
	var f2 float32 = float32(0.1)
	var f3 float32 = float32(1.0 / 3.0)

	fmt.Println(i64, i32, b, r, f64, f32)
	fmt.Println(f2, f3)
	fmt.Printf("%v %g\n", f2, f2)
	fmt.Println(string(r), string(b))
	fmt.Println(int64(f32), int(i64))
	fmt.Println(uint8(200))
}
