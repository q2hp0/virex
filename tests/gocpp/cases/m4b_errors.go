// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
)

func check(n int) error {
	if n < 0 {
		return errors.New("negative input")
	}
	if n == 0 {
		return fmt.Errorf("zero is not allowed (n=%d)", n)
	}
	return nil
}

func describe(err error) string {
	if err == nil {
		return "ok"
	}
	return err.Error()
}

func main() {
	fmt.Println(check(3))
	fmt.Println(check(0))
	fmt.Println(check(-1))

	var err error
	fmt.Println(err == nil, err != nil)

	err = check(0)
	fmt.Println(err != nil, err == nil)
	fmt.Println(describe(err))
	fmt.Println(describe(nil))

	base := errors.New("disk full")
	wrapped := fmt.Errorf("read failed: %w", base)
	fmt.Println(wrapped)

	fmt.Printf("err=%v\n", base)
	fmt.Printf("err=%s\n", base)
	fmt.Println(fmt.Sprint(base))
}
