// contributor: zenobiatranoss
package main

import (
	"encoding/csv"
	"fmt"
	"strings"
)

func main() {
	r := csv.NewReader(strings.NewReader("a,b\n1,2\n"))
	recs, err := r.ReadAll()
	fmt.Println(err == nil, len(recs), recs[0][0], recs[1][1])
}
