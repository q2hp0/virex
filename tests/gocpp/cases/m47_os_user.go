// contributor: zenobiatranoss
package main

import (
	"fmt"
	"os/user"
)

func main() {
	u, err := user.Current()
	fmt.Println(err == nil)
	fmt.Println(u.Uid != "")
	fmt.Println(u.Gid != "")
	fmt.Println(u.Username != "")
	fmt.Println(u.HomeDir != "")

	u2, err2 := user.LookupId(u.Uid)
	fmt.Println(err2 == nil)
	fmt.Println(u2.Uid == u.Uid)
	fmt.Println(u2.Username == u.Username)
	fmt.Println(u2.Gid == u.Gid)
	fmt.Println(u2.HomeDir == u.HomeDir)

	u3, err3 := user.Lookup(u.Username)
	fmt.Println(err3 == nil)
	fmt.Println(u3.Uid == u.Uid)
	fmt.Println(u3.Username == u.Username)

	g, err4 := user.LookupGroupId(u.Gid)
	fmt.Println(err4 == nil)
	fmt.Println(g.Gid == u.Gid)
	fmt.Println(g.Name != "")

	g2, err5 := user.LookupGroup(g.Name)
	fmt.Println(err5 == nil)
	fmt.Println(g2.Gid == g.Gid)
	fmt.Println(g2.Name == g.Name)

	_, err6 := user.LookupId("99999999999999")
	fmt.Println(err6 != nil)
	_, err7 := user.Lookup("__no_such_user_m47__")
	fmt.Println(err7 != nil)
}
