// contributor: zenobiatranoss
package main

import (
	"container/heap"
	"fmt"
	"sort"
)

type Person struct {
	Name string
	Age  int
}

type ByAge []Person

func (a ByAge) Len() int           { return len(a) }
func (a ByAge) Swap(i, j int)      { a[i], a[j] = a[j], a[i] }
func (a ByAge) Less(i, j int) bool { return a[i].Age < a[j].Age }

type ByName []Person

func (a ByName) Len() int           { return len(a) }
func (a ByName) Swap(i, j int)      { a[i], a[j] = a[j], a[i] }
func (a ByName) Less(i, j int) bool { return a[i].Name < a[j].Name }

type IntHeap []int

func (h IntHeap) Len() int           { return len(h) }
func (h IntHeap) Less(i, j int) bool { return h[i] < h[j] }
func (h IntHeap) Swap(i, j int)      { h[i], h[j] = h[j], h[i] }
func (h *IntHeap) Push(x any)        { *h = append(*h, x.(int)) }
func (h *IntHeap) Pop() any {
	old := *h
	n := len(old)
	x := old[n-1]
	*h = old[:n-1]
	return x
}

type Task struct {
	Name     string
	Priority int
	Seq      int
}

type TaskQueue []*Task

func (q TaskQueue) Len() int { return len(q) }
func (q TaskQueue) Less(i, j int) bool {
	return q[i].Priority < q[j].Priority
}
func (q TaskQueue) Swap(i, j int) { q[i], q[j] = q[j], q[i] }
func (q *TaskQueue) Push(x any) {
	*q = append(*q, x.(*Task))
}
func (q *TaskQueue) Pop() any {
	old := *q
	n := len(old)
	x := old[n-1]
	*q = old[:n-1]
	return x
}

func main() {
	people := []Person{
		{"alice", 30},
		{"bob", 25},
		{"carol", 35},
		{"dave", 25},
	}
	sort.Sort(ByAge(people))
	fmt.Println("by age:", people)
	fmt.Println("sorted:", sort.IsSorted(ByAge(people)))
	sort.Sort(sort.Reverse(ByName(people)))
	fmt.Println("by name reversed:", people)
	fmt.Println("reversed sorted:", sort.IsSorted(sort.Reverse(ByName(people))))

	// stable sort keeps the original order of equal keys.
	stable := []Person{
		{"e", 2},
		{"a", 1},
		{"d", 2},
		{"b", 1},
		{"c", 2},
	}
	sort.Stable(ByAge(stable))
	fmt.Println("stable:", stable)

	// a variable of the interface type.
	var sorter sort.Interface = ByAge(people)
	fmt.Println("iface len:", sorter.Len())
	sort.Sort(sorter)
	fmt.Println("iface sorted:", sort.IsSorted(sorter))

	// container/heap.
	h := &IntHeap{5, 2, 8, 1, 9, 3}
	heap.Init(h)
	fmt.Println("heap:", *h)
	heap.Push(h, 4)
	heap.Push(h, 0)
	fmt.Println("pushed:", *h)
	var popped []int
	for h.Len() > 0 {
		popped = append(popped, heap.Pop(h).(int))
	}
	fmt.Println("popped:", popped)

	// fix and remove.
	h2 := &IntHeap{10, 20, 30}
	heap.Init(h2)
	(*h2)[0] = 100
	heap.Fix(h2, 0)
	fmt.Println("fixed:", *h2)
	removed := heap.Remove(h2, 1).(int)
	fmt.Println("removed:", removed, "left:", *h2)

	// a heap of pointers.
	q := &TaskQueue{}
	heap.Init(q)
	heap.Push(q, &Task{"write", 3, 1})
	heap.Push(q, &Task{"test", 1, 2})
	heap.Push(q, &Task{"ship", 2, 3})
	heap.Push(q, &Task{"plan", 1, 4})
	for q.Len() > 0 {
		t := heap.Pop(q).(*Task)
		fmt.Println("task:", t.Name, t.Priority, t.Seq)
	}

	// an empty heap and single element heap are fine.
	empty := &IntHeap{}
	heap.Init(empty)
	fmt.Println("empty len:", empty.Len(), "sorted:", sort.IsSorted(empty))
	single := &IntHeap{7}
	heap.Init(single)
	fmt.Println("single:", *single)
}
