// contributor: zenobiatranoss
package main

import (
	"flag"
	"fmt"
	"time"
)

func main() {
	name := flag.String("name", "bob", "who to greet")
	count := flag.Int("count", 3, "how many")
	big := flag.Int64("big", 9000000000, "a big number")
	verbose := flag.Bool("verbose", false, "be loud")
	ratio := flag.Float64("ratio", 0.5, "the ratio")
	wait := flag.Duration("wait", 1500*time.Millisecond, "how long")

	var extra string
	flag.StringVar(&extra, "extra", "x", "extra value")
	var flagInt int
	flag.IntVar(&flagInt, "flagint", 7, "an int")

	fmt.Println("before parsed:", flag.Parsed())
	flag.Parse()
	fmt.Println("after parsed:", flag.Parsed())
	fmt.Println("narg:", flag.NArg(), "args:", flag.Args(), "nflag:", flag.NFlag())
	fmt.Println("defaults:", *name, *count, *big, *verbose, *ratio, *wait, extra, flagInt)

	fmt.Println("set name:", flag.Set("name", "alice"))
	fmt.Println("set count:", flag.Set("count", "42"))
	fmt.Println("set big:", flag.Set("big", "123456789012"))
	fmt.Println("set verbose:", flag.Set("verbose", "true"))
	fmt.Println("set ratio:", flag.Set("ratio", "2.25"))
	fmt.Println("set wait:", flag.Set("wait", "250ms"))
	fmt.Println("set extra:", flag.Set("extra", "y"))
	fmt.Println("set flagint:", flag.Set("flagint", "11"))
	fmt.Println("after set:", *name, *count, *big, *verbose, *ratio, *wait, extra, flagInt)
	fmt.Println("nflag after set:", flag.NFlag())

	fmt.Println("bad int:", flag.Set("count", "notanint"))
	fmt.Println("bad bool:", flag.Set("verbose", "maybe"))
	fmt.Println("bad duration:", flag.Set("wait", "soon"))
	fmt.Println("unknown:", flag.Set("nope", "1"))

	fmt.Println("arg 0:", flag.Arg(0), "arg 5:", flag.Arg(5))

	flag.PrintDefaults()
}
