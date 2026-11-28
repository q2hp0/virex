// contributor: zenobiatranoss
package main

import (
	"errors"
	"fmt"
	"io"
	"os"
)

type codeErr struct {
	Code int
	What string
}

func (e codeErr) Error() string { return fmt.Sprintf("code=%d %s", e.Code, e.What) }

func main() {
	e1 := errors.New("one")
	e2 := errors.New("two")

	// Join drops nils and returns nil when nothing is left.
	fmt.Println("empty", errors.Join())
	fmt.Println("nil only", errors.Join(nil, nil))
	j1 := errors.Join(nil, e1, nil)
	fmt.Println("one", j1, j1 == e1, errors.Is(j1, e1), errors.Unwrap(j1))
	j2 := errors.Join(e1, e2)
	fmt.Println("two", j2, errors.Is(j2, e1), errors.Is(j2, e2),
		errors.Unwrap(j2))
	j3 := errors.Join(e1, nil, e2, e1)
	fmt.Println("many", j3, errors.Is(j3, e2), errors.Is(j3, e1))

	// errors.As walks every cause of a joined error.
	c := codeErr{7, "bad"}
	jc := errors.Join(e1, c)
	var target codeErr
	fmt.Println("as joined", errors.As(jc, &target), target, target.Code)
	var missed codeErr
	fmt.Println("as miss", errors.As(errors.Join(e1, e2), &missed), missed)

	// Errorf with several %w verbs builds a multi-wrap error.
	f1 := fmt.Errorf("a: %w; b: %w", e1, e2)
	fmt.Println("f1", f1, errors.Is(f1, e1), errors.Is(f1, e2),
		errors.Unwrap(f1))
	f2 := fmt.Errorf("%w / %w", e1, c)
	fmt.Println("f2", f2, errors.As(f2, &target), target)
	f3 := fmt.Errorf("single %w", e1)
	fmt.Println("f3", f3, errors.Is(f3, e1), errors.Unwrap(f3) == e1)
	f4 := fmt.Errorf("indexed %[2]w then %[1]w", e1, e2)
	fmt.Println("f4", f4, errors.Is(f4, e1), errors.Is(f4, e2))

	// joins and wraps compose in either order.
	nested := errors.Join(fmt.Errorf("outer: %w", j2), io.EOF)
	fmt.Println("nested", nested, errors.Is(nested, e1),
		errors.Is(nested, io.EOF), errors.As(nested, &target))

	// os sentinels remain recognisable through a join.
	_, err := os.Open("/definitely/not/here")
	fmt.Println("os", err, errors.Is(err, os.ErrNotExist))
	joinedOS := errors.Join(e1, err)
	fmt.Println("joined os", errors.Is(joinedOS, os.ErrNotExist))
}
