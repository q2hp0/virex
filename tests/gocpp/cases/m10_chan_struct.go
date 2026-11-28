// contributor: zenobiatranoss
package main

import "fmt"

type job struct {
	id   int
	name string
}

type result struct {
	job job
	sq  int
	ok  bool
}

type id int

func worker(in chan job, out chan result) {
	for j := range in {
		out <- result{job: j, sq: j.id * j.id, ok: j.id%2 == 0}
	}
	close(out)
}

func main() {
	in := make(chan job, 4)
	out := make(chan result)
	go worker(in, out)
	for i := 1; i <= 3; i++ {
		in <- job{id: i, name: fmt.Sprintf("j%d", i)}
	}
	close(in)
	for r := range out {
		fmt.Println(r.job.id, r.job.name, r.sq, r.ok)
	}

	anyc := make(chan any, 2)
	anyc <- 42
	anyc <- "text"
	close(anyc)
	for v := range anyc {
		fmt.Println(v)
	}

	ptrc := make(chan *job, 1)
	ptrc <- &job{id: 9, name: "ptr"}
	j := <-ptrc
	fmt.Println(j.id, j.name)

	ids := make(chan id, 1)
	ids <- 7
	fmt.Println(<-ids)
}
