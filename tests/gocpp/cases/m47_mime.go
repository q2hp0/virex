// contributor: zenobiatranoss
package main

import (
	"fmt"
	"mime"
	"sort"
)

func main() {
	mt, params, err := mime.ParseMediaType("text/html; charset=UTF-8; boundary=something")
	fmt.Println(mt, params["charset"], params["boundary"], err == nil)

	mt2, p2, err2 := mime.ParseMediaType("text/plain")
	fmt.Println(mt2, len(p2), err2 == nil)

	fmt.Println(mime.FormatMediaType("text/html", map[string]string{"charset": "utf-8"}))
	fmt.Println(mime.FormatMediaType("text/html", map[string]string{}))
	fmt.Println(mime.FormatMediaType("image/png", nil))

	fmt.Println(mime.TypeByExtension(".html"))
	fmt.Println(mime.TypeByExtension(".HTML"))
	fmt.Println(mime.TypeByExtension(".json"))
	fmt.Println(mime.TypeByExtension(".png"))
	fmt.Println(mime.TypeByExtension(".unknownext47"))

	exts, err := mime.ExtensionsByType("text/css; charset=utf-8")
	sort.Strings(exts)
	fmt.Println(exts, err == nil)

	_, _, err = mime.ParseMediaType(";/")
	fmt.Println(err != nil)

	_, _, err = mime.ParseMediaType("text/plain; bad")
	fmt.Println(err == mime.ErrInvalidMediaParameter)
	fmt.Println(mime.ErrInvalidMediaParameter != nil)

	fmt.Println(mime.AddExtensionType(".zzz47", "application/x-zzz47") == nil)
	fmt.Println(mime.TypeByExtension(".zzz47"))
	e3, err3 := mime.ExtensionsByType("application/x-zzz47")
	sort.Strings(e3)
	fmt.Println(e3, err3 == nil)
}
