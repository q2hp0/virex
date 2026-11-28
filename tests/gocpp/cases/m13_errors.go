// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
	"os"
)

type CodeErr struct {
	Code int
	What string
}

func (e CodeErr) Error() string {
	return fmt.Sprintf("code %d: %s", e.Code, e.What)
}

type WrapErr struct {
	Inner error
}

func (e *WrapErr) Error() string { return "wrap: " + e.Inner.Error() }

func main() {
	base := errors.New("base")
	fmt.Println(base, base.Error())
	fmt.Println(errors.Is(base, base))
	fmt.Println(errors.Is(errors.New("base"), errors.New("base")))
	fmt.Println(errors.Is(base, nil), errors.Is(nil, nil))

	wrap := fmt.Errorf("outer: %w", base)
	fmt.Println(wrap)
	fmt.Println(errors.Is(wrap, base), errors.Is(base, wrap))
	fmt.Println(errors.Unwrap(wrap), errors.Is(errors.Unwrap(wrap), base))

	deep := fmt.Errorf("top: %w", fmt.Errorf("middle: %w", base))
	fmt.Println(deep)
	fmt.Println(errors.Is(deep, base))
	fmt.Println(errors.Unwrap(deep))
	fmt.Println(errors.Unwrap(errors.Unwrap(deep)))
	fmt.Println(errors.Unwrap(base) == nil)

	indexed := fmt.Errorf("%[1]w plus %[2]d", base, 7)
	fmt.Println(indexed, errors.Is(indexed, base))

	var ce CodeErr
	e1 := fmt.Errorf("failed: %w", CodeErr{Code: 3, What: "bad"})
	fmt.Println(errors.As(e1, &ce), ce.Code, ce.What, ce)
	var other *WrapErr
	fmt.Println(errors.As(e1, &other), other == nil)

	inner := errors.New("inner")
	e2 := fmt.Errorf("outer: %w", &WrapErr{Inner: inner})
	var we *WrapErr
	fmt.Println(errors.As(e2, &we), we.Error())
	fmt.Println(errors.Is(e2, inner))

	_, err := os.Stat("goc_m13_errors_missing")
	fmt.Println(err)
	fmt.Println(os.IsNotExist(err), errors.Is(err, os.ErrNotExist))
	fmt.Println(errors.Is(err, os.ErrExist), errors.Is(err, os.ErrPermission))

	wrapped := fmt.Errorf("stat failed: %w", err)
	fmt.Println(wrapped)
	fmt.Println(errors.Is(wrapped, os.ErrNotExist), os.IsNotExist(wrapped))
	fmt.Println(errors.Unwrap(wrapped) == nil)

	fmt.Println(errors.New("").Error())
}
