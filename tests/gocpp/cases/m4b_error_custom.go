// contributor: zenobiatranoss
package main

import "fmt"

type notFound struct {
	Key string
}

func (e notFound) Error() string {
	return "missing key: " + e.Key
}

type timeout struct {
	Seconds int
}

func (e *timeout) Error() string {
	return fmt.Sprintf("timed out after %d seconds", e.Seconds)
}

func lookup(key string) error {
	if key == "ok" {
		return nil
	}
	return notFound{Key: key}
}

func wait(n int) error {
	if n > 0 {
		return &timeout{Seconds: n}
	}
	return nil
}

func main() {
	var err error = notFound{"alpha"}
	fmt.Println(err)
	fmt.Println(err.Error())

	err = lookup("beta")
	fmt.Println(err)

	err = wait(5)
	fmt.Println(err)

	err = wait(0)
	fmt.Println(err == nil)

	var empty *timeout
	var wrapped error = empty
	fmt.Println(wrapped)
	fmt.Println(wrapped == nil)

	fmt.Printf("%v|%s\n", notFound{"gamma"}, notFound{"delta"})
}
