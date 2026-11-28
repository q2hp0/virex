// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sync"
	"sync/atomic"
)

type counters struct {
	hits atomic.Int64
	flag atomic.Bool
}

func bump(a *atomic.Int32, wg *sync.WaitGroup) {
	defer wg.Done()
	a.Add(1)
}

func main() {
	var x int32 = 5
	fmt.Println("add:", atomic.AddInt32(&x, 3), x)
	fmt.Println("load:", atomic.LoadInt32(&x))
	atomic.StoreInt32(&x, 9)
	fmt.Println("store:", x)
	fmt.Println("swap:", atomic.SwapInt32(&x, 11), x)
	fmt.Println("cas:", atomic.CompareAndSwapInt32(&x, 11, 20), x)
	fmt.Println("cas-miss:", atomic.CompareAndSwapInt32(&x, 11, 21), x)

	var u uint64 = 1 << 40
	fmt.Println("uadd:", atomic.AddUint64(&u, 5))
	fmt.Println("uswap:", atomic.SwapUint64(&u, 7), u)
	fmt.Println("ucas:", atomic.CompareAndSwapUint64(&u, 7, 8), u)

	var up uintptr = 100
	fmt.Println("padd:", atomic.AddUintptr(&up, 20))
	fmt.Println("pload:", atomic.LoadUintptr(&up))

	var a atomic.Int32
	fmt.Println("typed:", a.Add(2), a.Load())
	a.Store(7)
	fmt.Println("typed store:", a.Load(), a.Swap(9), a.Load())
	fmt.Println("typed cas:", a.CompareAndSwap(9, 10), a.Load())
	fmt.Println("typed cas miss:", a.CompareAndSwap(1, 2), a.Load())

	var b atomic.Bool
	fmt.Println("bool:", b.Load())
	b.Store(true)
	fmt.Println("bool store:", b.Load(), b.Swap(false), b.Load())
	fmt.Println("bool cas:", b.CompareAndSwap(false, true), b.Load())

	var wg sync.WaitGroup
	var n atomic.Int32
	i := 0
	for i < 8 {
		wg.Add(1)
		go bump(&n, &wg)
		i += 1
	}
	wg.Wait()
	fmt.Println("workers:", n.Load())

	var c counters
	c.hits.Add(3)
	c.hits.Add(4)
	c.flag.Store(true)
	fmt.Println("struct:", c.hits.Load(), c.flag.Load())

	var v atomic.Value
	fmt.Println("value empty:", v.Load())
	v.Store("hello")
	fmt.Println("value:", v.Load())
	fmt.Println("value swap:", v.Swap("world"), v.Load())
	fmt.Println("value cas:", v.CompareAndSwap("world", "again"), v.Load())
	fmt.Println("value cas miss:", v.CompareAndSwap("nope", "x"), v.Load())
}
