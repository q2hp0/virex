// contributor: zenobiatranoss
package main

import (
	"fmt"
	"strings"
	"text/scanner"
)

func main() {
	var s scanner.Scanner
	s.Init(strings.NewReader("hello 123 + world"))
	for tok := s.Scan(); tok != scanner.EOF; tok = s.Scan() {
		fmt.Println(tok, s.TokenText())
	}

	var s2 scanner.Scanner
	s2.Init(strings.NewReader("a = 42\n// hi\n\"str\""))
	s2.Filename = "f"
	for tok := s2.Scan(); tok != scanner.EOF; tok = s2.Scan() {
		fmt.Println(tok, scanner.TokenString(tok), s2.TokenText(), s2.Pos().Line, s2.Pos().Column)
	}

	var s3 scanner.Scanner
	s3.Init(strings.NewReader("a b"))
	fmt.Println(s3.Scan(), s3.TokenText(), s3.Peek())
	fmt.Println(s3.Next(), string(rune(s3.Peek())))
	fmt.Println(scanner.TokenString(scanner.Ident), scanner.TokenString(scanner.Int))

	var s4 scanner.Scanner
	s4.Init(strings.NewReader("ab"))
	s4.Scan()
	fmt.Println(s4.Line, s4.Column, s4.Offset)
	fmt.Println(s4.Position.Line)
	p := s4.Pos()
	fmt.Println(p.Line, p.Column)
	fmt.Println(p.IsValid())
	fmt.Println(p.String())
	var p2 scanner.Position
	fmt.Println(p2.IsValid())

	var s5 scanner.Scanner
	s5.Init(strings.NewReader("x"))
	s5.Filename = "g"
	s5.Scan()
	fmt.Println(s5.Position.Filename)
	fmt.Println(s5.Pos().Filename)
	fmt.Println(scanner.EOF, scanner.Ident, scanner.Int, scanner.Float)
	fmt.Println(scanner.Char, scanner.String, scanner.RawString, scanner.Comment)
}
