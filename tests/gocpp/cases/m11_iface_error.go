// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
)

type Coded interface {
	error
	Code() int
}

type AppErr struct {
	msg  string
	code int
}

func (e *AppErr) Error() string { return e.msg }
func (e *AppErr) Code() int     { return e.code }

type Plain struct{}

func (p Plain) Error() string { return "plain" }

func describe(a any) string {
	if c, ok := a.(Coded); ok {
		return fmt.Sprintf("coded %d: %s", c.Code(), c.Error())
	}
	if e, ok := a.(error); ok {
		return "error: " + e.Error()
	}
	return "other"
}

func main() {
	var errs []any
	errs = append(errs, &AppErr{msg: "boom", code: 42})
	errs = append(errs, Plain{})
	errs = append(errs, errors.New("generic"))
	errs = append(errs, 7)
	for _, e := range errs {
		fmt.Println(describe(e))
	}

	var c Coded = &AppErr{msg: "x", code: 7}
	fmt.Println(c.Error(), c.Code())

	switch v := errs[0].(type) {
	case Coded:
		fmt.Println("coded case", v.Code())
	case error:
		fmt.Println("error case", v.Error())
	}

	var none Coded
	fmt.Println(none == nil)
	c = nil
	fmt.Println(c == nil)
}
