// contributor: zenobiatranoss
package main

import (
	"crypto/sha3"
	"encoding/hex"
	"fmt"
)

func main() {
	fmt.Println(hex.EncodeToString(sha3.SumSHAKE128([]byte("data"), 16)))
	fmt.Println(hex.EncodeToString(sha3.SumSHAKE128([]byte("data"), 32)))
	fmt.Println(hex.EncodeToString(sha3.SumSHAKE256([]byte("data"), 16)))
	fmt.Println(hex.EncodeToString(sha3.SumSHAKE256([]byte("data"), 64)))
	fmt.Println(hex.EncodeToString(sha3.SumSHAKE128([]byte(""), 8)))
	fmt.Println(hex.EncodeToString(sha3.SumSHAKE256(nil, 0)))
	fmt.Println(hex.EncodeToString(sha3.SumSHAKE256(nil, 10)))
}
