// contributor: zenobiatranoss
package main

import (
	"fmt"
	"sort"
	"sync"
)

func main() {
	var m sync.Map

	m.Store("a", 1)
	m.Store("b", 2)
	m.Store("c", 3)

	v, ok := m.Load("a")
	fmt.Println("load", v, ok)
	_, ok = m.Load("missing")
	fmt.Println("load missing", ok)

	prev, loaded := m.LoadOrStore("a", 10)
	fmt.Println("loadorstore hit", prev, loaded)
	prev, loaded = m.LoadOrStore("d", 4)
	fmt.Println("loadorstore miss", prev, loaded)

	old, swapped := m.Swap("b", 20)
	fmt.Println("swap", old, swapped)
	old, swapped = m.Swap("e", 5)
	fmt.Println("swap miss", old, swapped)

	fmt.Println("cas ok", m.CompareAndSwap("b", 20, 21))
	fmt.Println("cas bad", m.CompareAndSwap("b", 20, 99))
	fmt.Println("cad ok", m.CompareAndDelete("b", 21))
	fmt.Println("cad bad", m.CompareAndDelete("b", 21))

	dv, deleted := m.LoadAndDelete("d")
	fmt.Println("loadanddelete", dv, deleted)
	_, deleted = m.LoadAndDelete("d")
	fmt.Println("loadanddelete missing", deleted)

	m.Delete("a")

	keys := []string{}
	m.Range(func(k, v any) bool {
		keys = append(keys, fmt.Sprintf("%v=%v", k, v))
		return true
	})
	sort.Strings(keys)
	fmt.Println("range", keys)

	count := 0
	m.Range(func(k, v any) bool {
		count++
		return false
	})
	fmt.Println("range stop", count)

	m.Clear()
	keys = keys[:0]
	m.Range(func(k, v any) bool {
		keys = append(keys, fmt.Sprintf("%v", k))
		return true
	})
	fmt.Println("after clear", len(keys))

	// a concurrent writer workload must leave every key behind.
	var cm sync.Map
	var wg sync.WaitGroup
	for g := 0; g < 8; g++ {
		wg.Add(1)
		go func(g int) {
			defer wg.Done()
			for i := 0; i < 100; i++ {
				cm.Store(fmt.Sprintf("%d-%d", g, i), i)
			}
		}(g)
	}
	wg.Wait()
	total := 0
	cm.Range(func(k, v any) bool {
		total++
		return true
	})
	fmt.Println("concurrent count", total)

	// sync.Pool with a New constructor in a composite literal.
	p := &sync.Pool{New: func() any { return "made" }}
	fmt.Println("pool new", p.Get())
	p.Put(7)
	fmt.Println("pool put", p.Get())
	fmt.Println("pool reuse", p.Get())

	// assigning New through a value handle must update the shared pool.
	var q sync.Pool
	q.New = func() any { return 99 }
	fmt.Println("pool assigned", q.Get())
	q.Put("x")
	fmt.Println("pool assigned put", q.Get())
	fmt.Println("pool assigned new", q.Get())

	var empty sync.Pool
	fmt.Println("pool empty", empty.Get())

	// sync.Cond with a Mutex: Signal wakes one waiter.
	var mu sync.Mutex
	cond := sync.NewCond(&mu)
	ready := false
	done := make(chan bool)
	go func() {
		mu.Lock()
		for !ready {
			cond.Wait()
		}
		mu.Unlock()
		done <- true
	}()
	mu.Lock()
	ready = true
	cond.Signal()
	mu.Unlock()
	_ = <-done
	fmt.Println("cond signaled")

	// sync.Cond with an RWMutex.
	var rw sync.RWMutex
	rcond := sync.NewCond(&rw)
	rflag := false
	rdone := make(chan bool)
	go func() {
		rw.Lock()
		for !rflag {
			rcond.Wait()
		}
		rw.Unlock()
		rdone <- true
	}()
	rw.Lock()
	rflag = true
	rcond.Signal()
	rw.Unlock()
	_ = <-rdone
	fmt.Println("rw cond signaled")

	// Broadcast releases every waiter.
	var bmu sync.Mutex
	bcond := sync.NewCond(&bmu)
	started := 0
	finished := 0
	var bw sync.WaitGroup
	for i := 0; i < 4; i++ {
		bw.Add(1)
		go func() {
			defer bw.Done()
			bmu.Lock()
			started++
			bcond.Wait()
			finished++
			bmu.Unlock()
		}()
	}
	for {
		bmu.Lock()
		n := started
		bmu.Unlock()
		if n == 4 {
			break
		}
	}
	bmu.Lock()
	bcond.Broadcast()
	bmu.Unlock()
	bw.Wait()
	fmt.Println("cond broadcast", finished)
}
