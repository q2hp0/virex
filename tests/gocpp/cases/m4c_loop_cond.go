// contributor: zenobiatranoss
package main

import "fmt"

// every loop condition below is re-evaluated on each iteration and some of them
// need a temporary for an index read. a temporary hoisted out of the loop would
// read the wrong byte or run past the end, so the emitted code has to keep it
// inside the condition.

func isDigit(ch byte) bool {
	return ch >= '0' && ch <= '9'
}

func scan(s string) []int {
	out := []int{}
	i := 0
	for i < len(s) && isDigit(s[i]) {
		out = append(out, int(s[i]-'0'))
		i++
	}
	return out
}

func countDigits(s string) int {
	n := 0
	i := 0
	for i < len(s) {
		if isDigit(s[i]) || s[i] == '_' {
			n++
		}
		i++
	}
	return n
}

func firstOf(s string, want byte) int {
	i := 0
	for i < len(s) && s[i] != want {
		i++
	}
	if i < len(s) && s[i] == want {
		return i
	}
	return -1
}

func step(ch byte) int {
	if ch == ' ' {
		return 2
	}
	return 1
}

func walk(s string) int {
	total := 0
	for i := 0; i < len(s); i += step(s[i]) {
		total += int(s[i])
	}
	return total
}

// the right operand of || must not run when the left side already decided the
// result, otherwise the empty string case reads s[0] out of range.
func safeHead(s string) byte {
	if len(s) > 0 && s[0] == '#' {
		return '!'
	}
	if len(s) == 0 || s[0] != '#' {
		return '?'
	}
	return s[0]
}

func main() {
	fmt.Println(scan("123abc456"))
	fmt.Println(scan("abc"))
	fmt.Println(countDigits("a1b2_3"))
	fmt.Println(firstOf("hello", 'l'))
	fmt.Println(firstOf("hello", 'z'))
	fmt.Println(walk("a b c"))
	fmt.Println(safeHead("#tag"), safeHead("plain"), safeHead(""))
}
