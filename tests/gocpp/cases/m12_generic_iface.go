// contributor: zenobiatranoss
package main

import "fmt"

// interface constraints. a type parameter can be bound by a named or inline
// interface, or by error. method calls on the type parameter dispatch to the
// concrete instantiation, and fmt formats it through the same method.

type Stringer interface {
	String() string
}

type MyInt int

func (m MyInt) String() string {
	return fmt.Sprintf("MyInt(%d)", int(m))
}

type Label struct {
	Text string
}

func (l Label) String() string {
	return "label:" + l.Text
}

type ErrKind struct {
	Code int
}

func (e ErrKind) Error() string {
	return fmt.Sprintf("err%d", e.Code)
}

func Show[T Stringer](x T) string {
	return "show:" + x.String()
}

func Describe[T interface{ String() string }](x T) string {
	return fmt.Sprint("desc:", x)
}

func Wrap[T error](e T) string {
	return "wrap:" + e.Error()
}

func PrintErr[T error](e T) string {
	return fmt.Sprint(e)
}

type Box[T any] struct {
	V T
}

func (b Box[T]) String() string {
	return fmt.Sprintf("Box(%v)", b.V)
}

type PairErr[T any] struct {
	V T
}

func (p PairErr[T]) Error() string {
	return fmt.Sprintf("PairErr(%v)", p.V)
}

func main() {
	fmt.Println(Show(MyInt(3)))
	fmt.Println(Show(Label{Text: "x"}))
	fmt.Println(Describe(MyInt(4)))
	fmt.Println(Wrap(ErrKind{Code: 7}))
	fmt.Println(PrintErr(ErrKind{Code: 9}))

	var s Stringer = MyInt(5)
	fmt.Println(s.String())
	fmt.Println(Show(Box[int]{V: 2}))
	fmt.Println(Describe(Box[string]{V: "z"}))

	var e error = PairErr[int]{V: 8}
	fmt.Println(e.Error())
	fmt.Println(fmt.Sprint(PairErr[string]{V: "q"}))
}
