// contributor: zenobiatranoss
package main

import (
	"context"
	"errors"
	"fmt"
	"time"
)

func report(ctx context.Context) {
	select {
	case <-ctx.Done():
		fmt.Println("done", ctx.Err() == context.Canceled,
			errors.Is(ctx.Err(), context.Canceled))
	case <-time.After(2 * time.Second):
		fmt.Println("too late")
	}
}

func main() {
	bg := context.Background()
	fmt.Println("background", bg.Err(), bg)

	ctx, cancel := context.WithCancel(bg)
	fmt.Println("active", ctx.Err())
	cancel()
	report(ctx)
	fmt.Println("cause", context.Cause(ctx))

	val := context.WithValue(bg, "k", "value")
	fmt.Println("value", val.Value("k"), val.Value("other"))
	child := context.WithValue(val, "n", 7)
	fmt.Println("nested", child.Value("k"), child.Value("n"))
	fmt.Println("without", context.WithoutCancel(ctx).Err())

	cc, ccancel := context.WithCancelCause(bg)
	ccancel(errors.New("custom reason"))
	<-cc.Done()
	fmt.Println("cause err", cc.Err() == context.Canceled,
		context.Cause(cc))

	tc, tcancel := context.WithTimeout(bg, 20*time.Millisecond)
	defer tcancel()
	start := time.Now()
	select {
	case <-tc.Done():
		fmt.Println("timeout", tc.Err() == context.DeadlineExceeded,
			time.Since(start) >= 5*time.Millisecond)
	case <-time.After(2 * time.Second):
		fmt.Println("timeout late")
	}

	deadline, ok := tc.Deadline()
	fmt.Println("deadline", ok, !deadline.IsZero())

	afterCalled := make(chan string, 1)
	context.AfterFunc(bg, func() { afterCalled <- "fired" })
	stop := context.AfterFunc(bg, func() { afterCalled <- "stopped" })
	fmt.Println("stop", stop())
	bg2, cancel2 := context.WithCancel(bg)
	context.AfterFunc(bg2, func() { afterCalled <- "child" })
	cancel2()
	<-bg2.Done()
	fmt.Println("after", <-afterCalled)

	timer := time.NewTimer(20 * time.Millisecond)
	t0 := time.Now()
	<-timer.C
	fmt.Println("timer", time.Since(t0) >= 5*time.Millisecond, timer.Stop())

	timer2 := time.NewTimer(50 * time.Millisecond)
	fmt.Println("reset", timer2.Reset(10*time.Millisecond))
	<-timer2.C
	fmt.Println("reset fired", timer2.Stop())

	ticker := time.NewTicker(10 * time.Millisecond)
	t1 := time.Now()
	<-ticker.C
	fmt.Println("ticker", time.Since(t1) >= 5*time.Millisecond)
	ticker.Stop()

	ch := make(chan string, 1)
	time.AfterFunc(10*time.Millisecond, func() { ch <- "afterfunc" })
	fmt.Println("afterfunc", <-ch)

	select {
	case <-time.After(10 * time.Millisecond):
		fmt.Println("after channel")
	}
	<-time.Tick(10 * time.Millisecond)
	fmt.Println("tick channel")
}
