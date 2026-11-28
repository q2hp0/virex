// contributor: zenobiatranoss
package main

import (
	"fmt"
	"net/url"
)

func main() {
	var user *url.Userinfo
	fmt.Println(user.Username(), user.String())
	pw, ok := user.Password()
	fmt.Printf("%q %v\n", pw, ok)

	var u *url.URL
	fmt.Println("before")
	fmt.Println(u.String())
	fmt.Println("after")
}
