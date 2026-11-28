// contributor: zenobiatranoss
package main

import (
	"context"
	"fmt"
	"os"
	"os/signal"
	"syscall"
	"time"
)

func main() {
	pid := os.Getpid()
	fmt.Println("pid", pid > 0)
	fmt.Println("intr", os.Interrupt == syscall.SIGINT)
	fmt.Println("same", syscall.SIGTERM == syscall.SIGTERM)

	ch := make(chan os.Signal, 4)
	signal.Notify(ch, syscall.SIGUSR1, os.Interrupt)
	if err := syscall.Kill(pid, syscall.SIGUSR1); err != nil {
		fmt.Println("kill usr1 failed", err)
	}
	select {
	case s := <-ch:
		fmt.Println("usr1", s == syscall.SIGUSR1, s)
	case <-time.After(time.Second):
		fmt.Println("usr1 missing")
	}

	signal.Stop(ch)

	fmt.Println("ignored before", signal.Ignored(syscall.SIGUSR2))
	signal.Ignore(syscall.SIGUSR2)
	fmt.Println("ignored set", signal.Ignored(syscall.SIGUSR2))
	signal.Ignore()
	fmt.Println("ignored all", signal.Ignored(syscall.SIGUSR2))
	signal.Reset()
	fmt.Println("ignored reset all", signal.Ignored(syscall.SIGUSR2))
	signal.Reset(syscall.SIGUSR2)
	fmt.Println("ignored reset", signal.Ignored(syscall.SIGUSR2))

	ch2 := make(chan os.Signal, 1)
	signal.Notify(ch2, syscall.SIGUSR2)
	fmt.Println("ignored after notify", signal.Ignored(syscall.SIGUSR2))
	signal.Stop(ch2)

	ctx, stop := signal.NotifyContext(context.Background(), syscall.SIGTERM)
	fmt.Println("ctx active", ctx.Err() == nil)
	if err := syscall.Kill(pid, syscall.SIGTERM); err != nil {
		fmt.Println("kill term failed", err)
	}
	select {
	case <-ctx.Done():
		fmt.Println("ctx done", ctx.Err() == context.Canceled,
			context.Cause(ctx))
	case <-time.After(time.Second):
		fmt.Println("ctx missing")
	}
	stop()

	fmt.Println("complete")
}
