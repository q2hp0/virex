// contributor: zenobiatranoss
package main

import "fmt"

type Point struct {
	X int
	Y int
}

func (p Point) String() string {
	return fmt.Sprintf("(%d,%d)", p.X, p.Y)
}

type Box struct {
	Value any
	Tag   string
}

func describe(v any) string {
	switch x := v.(type) {
	case nil:
		return "nil"
	case int:
		return fmt.Sprintf("int %d", x)
	case string:
		return "string " + x
	case bool:
		if x {
			return "bool true"
		}
		return "bool false"
	case Point:
		return "point " + x.String()
	case *Point:
		return fmt.Sprintf("ptr %d", x.X)
	default:
		return fmt.Sprintf("other %v", x)
	}
}

func identity(v any) any {
	return v
}

func first(v any) any {
	if v == nil {
		return "none"
	}
	return v
}

func main() {
	var a any = 42
	fmt.Println(a)
	fmt.Println(describe(a))

	n, ok := a.(int)
	fmt.Println(n, ok)
	s, ok := a.(string)
	fmt.Println(s == "", ok)

	a = "hello"
	fmt.Println(describe(a))
	fmt.Println(identity(a))

	a = nil
	fmt.Println(describe(a))
	fmt.Println(a == nil)
	fmt.Println(first(a))

	values := []any{1, "two", true, nil, Point{3, 4}, &Point{5, 6}}
	for _, v := range values {
		fmt.Println(describe(v))
	}

	var x any = 7
	var y any = 7
	fmt.Println(x == y, x != y)
	fmt.Println(x == 7, x == "7")
	fmt.Println(x == 7.0)

	box := Box{Value: 9, Tag: "nine"}
	fmt.Println(box.Tag, box.Value)
	box.Value = "changed"
	fmt.Println(box.Value)

	m := map[string]any{"a": 1, "b": "two"}
	fmt.Println(m["a"], m["b"])
	fmt.Println(describe(m["a"]), describe(m["b"]))

	var list []any
	list = append(list, 1, "two", false)
	fmt.Println(list)

	fmt.Println(identity(3.5))
	fmt.Println(identity([]int{1, 2, 3}))

	var e any = 3.25
	if f, ok := e.(float64); ok {
		fmt.Println(f * 2)
	}
	if _, ok := e.(int); !ok {
		fmt.Println("not int")
	}
}
