// contributor: zenobiatranoss
package main

import (
	"context"
	"errors"
	"fmt"
	"time"
)

func wait(ctx context.Context, out chan<- string) {
	select {
	case <-ctx.Done():
		out <- ctx.Err().Error()
	case <-time.After(time.Second):
		out <- "late"
	}
}

func main() {
	root, cancel := context.WithCancel(context.Background())
	a, ca := context.WithCancel(root)
	b, cb := context.WithTimeout(root, time.Second)
	value := context.WithValue(a, "user", "ada")
	oa := make(chan string, 1)
	ob := make(chan string, 1)
	go wait(value, oa)
	go wait(b, ob)
	cancel()
	fmt.Println("children", <-oa, <-ob)
	fmt.Println("delegated", value.Value("user"), value.Err() == context.Canceled)
	fmt.Println("cause", context.Cause(value) == context.Canceled)
	ca()
	cb()
	fmt.Println("after cancels", a.Err(), b.Err())

	kept := context.WithoutCancel(value)
	fmt.Println("kept", kept.Err(), kept.Value("user"), kept.Done() == nil)

	reason := errors.New("stopped by parent")
	c1, stop1 := context.WithCancelCause(context.Background())
	c2, _ := context.WithCancel(root)
	context.AfterFunc(c2, func() { stop1(reason) })
	cancel()
	<-c1.Done()
	fmt.Println("cause chain", c1.Err() == context.Canceled, context.Cause(c1))

	reason2 := errors.New("deadline reason")
	dc, dcancel := context.WithDeadlineCause(context.Background(),
		time.Now().Add(10*time.Millisecond), reason2)
	defer dcancel()
	<-dc.Done()
	fmt.Println("deadline cause", dc.Err() == context.DeadlineExceeded,
		context.Cause(dc))

	stopped := make(chan bool, 1)
	stop := context.AfterFunc(context.Background(), func() { stopped <- true })
	fmt.Println("stop result", stop(), stop())

	t := time.NewTimer(time.Second)
	fmt.Println("timer stop", t.Stop(), t.Stop())
	fmt.Println("timer reset", t.Reset(10*time.Millisecond))
	<-t.C
	fmt.Println("timer done", t.Stop())

	tk := time.NewTicker(10 * time.Millisecond)
	count := 0
	for count < 2 {
		select {
		case <-tk.C:
			count++
		case <-time.After(time.Second):
			count = 9
		}
	}
	fmt.Println("ticks", count)
	tk.Reset(10 * time.Millisecond)
	<-tk.C
	fmt.Println("reset tick")
	tk.Stop()
}
