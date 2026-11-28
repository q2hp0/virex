// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strings"
)

var greet = strings.ToUpper("hello")
var count int

func init() {
	count = 7
	greet = greet + "/init"
}

func Add(a, b int) int { return a + b }

func Show() { fmt.Println("show", greet, count) }
