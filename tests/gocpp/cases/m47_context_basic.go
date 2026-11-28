// contributor: zenobiatranoss
package main

import (
	"context"
	"fmt"
)

func main() {
	ctx := context.Background()
	fmt.Println(ctx.Err() == nil)
	ctx2, cancel := context.WithCancel(ctx)
	fmt.Println(ctx2.Err() == nil)
	cancel()
	fmt.Println(ctx2.Err() != nil)
	fmt.Println(context.Canceled != nil)
}
